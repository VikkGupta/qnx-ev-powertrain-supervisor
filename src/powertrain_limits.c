/*
 * EVPS Process 2: local battery/motor operating-envelope service.
 *
 * v0.4 retains the v0.3 shared motor/inverter efficiency as the plant and interprets
 * EVPS_MAX_BATTERY_POWER_W as a battery-terminal electrical-power limit.
 * The service independently re-evaluates the envelope before torque is applied.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "evps_messages.h"
#include "evps_model.h"

typedef union {
    uint16_t type;
    struct _pulse pulse;
    evps_limits_request_t limits_request;
    evps_torque_accept_request_t accept_request;
} limits_receive_buffer_t;

static float clamp_float(float value, float low, float high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static int header_is_valid(const evps_message_header_t *header,
                            const struct _msg_info *info,
                            uint16_t expected_type,
                            size_t expected_size)
{
    return header->type == expected_type &&
           header->version == EVPS_PROTOCOL_VERSION &&
           header->message_size == expected_size &&
           header->source_id == EVPS_SOURCE_PLANT &&
           info->msglen == (int64_t)expected_size &&
           info->srcmsglen == (int64_t)expected_size;
}

static void calculate_limits(const evps_measurement_t *m,
                             evps_limits_reply_t *reply,
                             uint32_t sequence,
                             uint64_t timestamp_ns)
{
    float battery_power_limit_w = EVPS_MAX_BATTERY_POWER_W;
    float motor_torque_limit_nm = EVPS_MAX_MOTOR_TORQUE_NM;
    float battery_torque_limit_nm;
    float motor_temperature_scale = 1.0f;
    uint32_t flags = 0u;

    /* Battery temperature derating: full terminal power to 40 C, then linear. */
    if (m->battery_temperature_reported_c > 40.0f) {
        float excess_c = m->battery_temperature_reported_c - 40.0f;
        battery_power_limit_w = EVPS_MAX_BATTERY_POWER_W - (1600.0f * excess_c);
        battery_power_limit_w = clamp_float(battery_power_limit_w, 0.0f,
                                            EVPS_MAX_BATTERY_POWER_W);
        flags |= EVPS_LIMIT_BATTERY_DERATED;
    }

    /* Low-SOC derating begins below 15%. */
    if (m->battery_soc_0_1 < 0.15f) {
        float soc_scale = m->battery_soc_0_1 / 0.15f;
        battery_power_limit_w *= clamp_float(soc_scale, 0.0f, 1.0f);
        flags |= EVPS_LIMIT_LOW_SOC_DERATED;
    }

    /* Motor torque derating begins above 85 C and reaches zero at 120 C. */
    if (m->motor_temperature_c > 85.0f) {
        motor_temperature_scale = (120.0f - m->motor_temperature_c) / 35.0f;
        motor_temperature_scale = clamp_float(motor_temperature_scale, 0.0f, 1.0f);
        flags |= EVPS_LIMIT_MOTOR_DERATED;
    }
    motor_torque_limit_nm *= motor_temperature_scale;

    /*
     * Convert the same battery-terminal-power limit into motor torque used by
     * the plant's Pbattery = Pmotor / eta_motor_inverter relationship.
     */
    battery_torque_limit_nm =
        evps_motor_torque_limit_from_battery_power(battery_power_limit_w,
                                                   m->motor_speed_rad_s);

    if (battery_torque_limit_nm + 0.001f < motor_torque_limit_nm) {
        motor_torque_limit_nm = battery_torque_limit_nm;
        flags |= EVPS_LIMIT_POWER_CAPPED;
    }

    memset(reply, 0, sizeof(*reply));
    reply->header.type = EVPS_MSG_LIMITS_REPLY;
    reply->header.version = EVPS_PROTOCOL_VERSION;
    reply->header.sequence = sequence;
    reply->header.timestamp_ns = timestamp_ns;
    reply->header.message_size = sizeof(*reply);
    reply->header.source_id = EVPS_SOURCE_LIMITS;
    reply->max_drive_torque_nm = clamp_float(motor_torque_limit_nm, 0.0f,
                                             EVPS_MAX_MOTOR_TORQUE_NM);
    reply->max_regen_torque_nm = 0.0f;
    reply->max_discharge_power_w = battery_power_limit_w;
    reply->max_charge_power_w = 0.0f;
    reply->limit_flags = flags;
}

static void make_invalid_limits_reply(evps_limits_reply_t *reply,
                                      uint32_t sequence,
                                      uint64_t timestamp_ns)
{
    memset(reply, 0, sizeof(*reply));
    reply->header.type = EVPS_MSG_LIMITS_REPLY;
    reply->header.version = EVPS_PROTOCOL_VERSION;
    reply->header.sequence = sequence;
    reply->header.timestamp_ns = timestamp_ns;
    reply->header.message_size = sizeof(*reply);
    reply->header.source_id = EVPS_SOURCE_LIMITS;
    reply->max_drive_torque_nm = 0.0f;
    reply->max_regen_torque_nm = 0.0f;
    reply->max_discharge_power_w = 0.0f;
    reply->max_charge_power_w = 0.0f;
    reply->limit_flags = EVPS_LIMIT_INVALID_MEASUREMENT;
}

static int run_server(void)
{
    name_attach_t *attach;
    limits_receive_buffer_t incoming;
    struct _msg_info info;

    attach = name_attach(NULL, EVPS_SERVICE_LIMITS, 0);
    if (attach == NULL) {
        perror("[limits] name_attach");
        return EXIT_FAILURE;
    }

    printf("[limits] v0.4 ready. Service: /dev/name/local/%s\n",
           EVPS_SERVICE_LIMITS);
    printf("[limits] Battery power cap is terminal electrical power; motor/inverter eta=%.2f.\n",
           (double)EVPS_MOTOR_INVERTER_EFFICIENCY);
    fflush(stdout);

    for (;;) {
        rcvid_t rcvid;
        memset(&incoming, 0, sizeof(incoming));
        rcvid = MsgReceive(attach->chid, &incoming, sizeof(incoming), &info);
        if (rcvid == -1) {
            perror("[limits] MsgReceive");
            name_detach(attach, 0);
            return EXIT_FAILURE;
        }

        if (rcvid == 0) {
            if (incoming.pulse.code == _PULSE_CODE_DISCONNECT) {
                ConnectDetach(incoming.pulse.scoid);
            }
            continue;
        }

        if (info.msglen < (int64_t)sizeof(uint16_t) ||
            info.srcmsglen < (int64_t)sizeof(uint16_t)) {
            MsgError(rcvid, EINVAL);
            continue;
        }

        if (incoming.type == EVPS_MSG_LIMITS_REQUEST) {
            evps_limits_reply_t reply;
            const evps_limits_request_t *request = &incoming.limits_request;

            if (!header_is_valid(&request->header, &info,
                                 EVPS_MSG_LIMITS_REQUEST, sizeof(*request))) {
                MsgError(rcvid, EINVAL);
                continue;
            }
            if (!evps_measurement_is_valid(&request->measurement)) {
                /* Fail closed but reply so the supervisor can enter SAFE. */
                make_invalid_limits_reply(&reply, request->header.sequence,
                                          request->header.timestamp_ns);
            } else {
                calculate_limits(&request->measurement, &reply,
                                 request->header.sequence,
                                 request->header.timestamp_ns);
            }

            if (MsgReply(rcvid, EOK, &reply, sizeof(reply)) == -1) {
                perror("[limits] MsgReply limits");
                name_detach(attach, 0);
                return EXIT_FAILURE;
            }
        } else if (incoming.type == EVPS_MSG_TORQUE_ACCEPT_REQUEST) {
            evps_torque_accept_reply_t reply;
            evps_limits_reply_t current_limits;
            const evps_torque_accept_request_t *request = &incoming.accept_request;
            float proposed = request->supervisor_permitted_torque_nm;
            float accepted;
            uint32_t clamp_applied;

            if (!header_is_valid(&request->header, &info,
                                 EVPS_MSG_TORQUE_ACCEPT_REQUEST, sizeof(*request))) {
                MsgError(rcvid, EINVAL);
                continue;
            }
            if (!evps_float_is_finite(proposed) || proposed < 0.0f ||
                proposed > EVPS_MAX_MOTOR_TORQUE_NM) {
                MsgError(rcvid, ERANGE);
                continue;
            }

            if (!evps_measurement_is_valid(&request->measurement)) {
                make_invalid_limits_reply(&current_limits,
                                          request->header.sequence,
                                          request->header.timestamp_ns);
            } else {
                calculate_limits(&request->measurement, &current_limits,
                                 request->header.sequence,
                                 request->header.timestamp_ns);
            }

            accepted = proposed;
            clamp_applied = 0u;
            if (accepted > current_limits.max_drive_torque_nm) {
                accepted = current_limits.max_drive_torque_nm;
                clamp_applied = 1u;
            }

            memset(&reply, 0, sizeof(reply));
            reply.header.type = EVPS_MSG_TORQUE_ACCEPT_REPLY;
            reply.header.version = EVPS_PROTOCOL_VERSION;
            reply.header.sequence = request->header.sequence;
            reply.header.timestamp_ns = request->header.timestamp_ns;
            reply.header.message_size = sizeof(reply);
            reply.header.source_id = EVPS_SOURCE_LIMITS;
            reply.supervisor_permitted_torque_nm = proposed;
            reply.locally_accepted_torque_nm = accepted;
            reply.local_max_torque_nm = current_limits.max_drive_torque_nm;
            reply.clamp_applied = clamp_applied;
            reply.limit_flags = current_limits.limit_flags;

            if (MsgReply(rcvid, EOK, &reply, sizeof(reply)) == -1) {
                perror("[limits] MsgReply torque acceptance");
                name_detach(attach, 0);
                return EXIT_FAILURE;
            }

            if (clamp_applied != 0u) {
                printf("[limits] seq=%lu locally clamped supervisor torque %.2f -> %.2f Nm (flags=0x%08lx)\n",
                       (unsigned long)request->header.sequence,
                       (double)proposed, (double)accepted,
                       (unsigned long)current_limits.limit_flags);
                fflush(stdout);
            }
        } else {
            MsgError(rcvid, ENOSYS);
        }
    }
}

int main(void)
{
    return run_server();
}
