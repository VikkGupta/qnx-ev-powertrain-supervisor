/*
 * EVPS Process 3: central deterministic vehicle supervisor.
 *
 * Validates data freshness, request/limit consistency and basic operating
 * envelopes. It returns NORMAL, DEGRADED or SAFE plus permitted propulsion
 * torque. v0.4 adds an independent supervisor-owned thermal state observer
 * and a cross-domain residual bank. Residuals are diagnostic-only; the
 * integrity monitor does not alter torque in this increment.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "evps_messages.h"
#include "evps_integrity.h"

typedef union {
    uint16_t type;
    struct _pulse pulse;
    evps_supervisor_request_t request;
} supervisor_receive_buffer_t;

static uint64_t monotonic_now_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
        return 0ULL;
    }
    return ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
}

static float min_float(float a, float b)
{
    return (a < b) ? a : b;
}

static int request_header_is_valid(const evps_supervisor_request_t *request,
                                   const struct _msg_info *info)
{
    return request->header.type == EVPS_MSG_SUPERVISOR_REQ &&
           request->header.version == EVPS_PROTOCOL_VERSION &&
           request->header.message_size == sizeof(*request) &&
           request->header.source_id == EVPS_SOURCE_PLANT &&
           info->msglen == (int64_t)sizeof(*request) &&
           info->srcmsglen == (int64_t)sizeof(*request);
}

static int limits_reply_is_valid(const evps_supervisor_request_t *request)
{
    const evps_limits_reply_t *limits = &request->limits;

    if (limits->header.type != EVPS_MSG_LIMITS_REPLY ||
        limits->header.version != EVPS_PROTOCOL_VERSION ||
        limits->header.message_size != sizeof(*limits) ||
        limits->header.source_id != EVPS_SOURCE_LIMITS ||
        limits->header.sequence != request->header.sequence ||
        limits->header.timestamp_ns != request->header.timestamp_ns) {
        return 0;
    }

    if (!evps_float_is_finite(limits->max_drive_torque_nm) ||
        !evps_float_is_finite(limits->max_regen_torque_nm) ||
        !evps_float_is_finite(limits->max_discharge_power_w) ||
        !evps_float_is_finite(limits->max_charge_power_w) ||
        limits->max_drive_torque_nm < 0.0f ||
        limits->max_drive_torque_nm > EVPS_MAX_MOTOR_TORQUE_NM ||
        limits->max_discharge_power_w < 0.0f ||
        limits->max_discharge_power_w > EVPS_MAX_BATTERY_POWER_W) {
        return 0;
    }

    return 1;
}

static void make_supervisor_reply(const evps_supervisor_request_t *request,
                                  evps_integrity_state_t *integrity_state,
                                  evps_supervisor_reply_t *reply)
{
    const evps_measurement_t *m = &request->measurement;
    uint64_t now_ns = monotonic_now_ns();
    uint32_t faults = 0u;
    uint32_t mode = EVPS_MODE_NORMAL;
    float permitted_torque_nm = m->requested_motor_torque_nm;
    evps_integrity_report_t integrity_report;

    memset(&integrity_report, 0, sizeof(integrity_report));
    if (!evps_measurement_is_valid(m)) {
        integrity_report.immediate_flags = EVPS_INTEGRITY_INVALID_SAMPLE;
        integrity_report.persistent_flags = EVPS_INTEGRITY_INVALID_SAMPLE;
        integrity_report.observer_valid = 0u;
        faults |= EVPS_FAULT_INVALID_DATA;
        mode = EVPS_MODE_SAFE;
    } else if (evps_integrity_update(integrity_state, m,
                                    request->header.sequence,
                                    &integrity_report) != 0) {
        integrity_report.immediate_flags |= EVPS_INTEGRITY_OBSERVER_INVALID;
        integrity_report.observer_valid = 0u;
    }

    if (now_ns == 0ULL || now_ns < request->header.timestamp_ns ||
        (now_ns - request->header.timestamp_ns) > EVPS_MAX_SAMPLE_AGE_NS) {
        faults |= EVPS_FAULT_STALE_DATA;
        mode = EVPS_MODE_SAFE;
    }

    if (!limits_reply_is_valid(request)) {
        faults |= EVPS_FAULT_INVALID_LIMITS;
        mode = EVPS_MODE_SAFE;
    }
    if ((request->limits.limit_flags & EVPS_LIMIT_INVALID_MEASUREMENT) != 0u) {
        faults |= EVPS_FAULT_INVALID_DATA | EVPS_FAULT_INVALID_LIMITS;
        mode = EVPS_MODE_SAFE;
    }

    if (m->battery_voltage_v < 270.0f || m->battery_voltage_v > 430.0f) {
        faults |= EVPS_FAULT_BATTERY_VOLTAGE;
        mode = EVPS_MODE_SAFE;
    }

    if (m->battery_soc_0_1 <= 0.02f) {
        faults |= EVPS_FAULT_LOW_SOC;
        mode = EVPS_MODE_SAFE;
    }

    if (m->battery_temperature_reported_c >= 65.0f) {
        faults |= EVPS_FAULT_BATTERY_HOT;
        mode = EVPS_MODE_SAFE;
    } else if (m->battery_temperature_reported_c >= 50.0f) {
        faults |= EVPS_FAULT_BATTERY_HOT;
        if (mode != EVPS_MODE_SAFE) mode = EVPS_MODE_DEGRADED;
    }

    if (m->motor_temperature_c >= 115.0f) {
        faults |= EVPS_FAULT_MOTOR_HOT;
        mode = EVPS_MODE_SAFE;
    } else if (m->motor_temperature_c >= 95.0f) {
        faults |= EVPS_FAULT_MOTOR_HOT;
        if (mode != EVPS_MODE_SAFE) mode = EVPS_MODE_DEGRADED;
    }

    if (m->battery_soc_0_1 <= 0.10f && mode == EVPS_MODE_NORMAL) {
        faults |= EVPS_FAULT_LOW_SOC;
        mode = EVPS_MODE_DEGRADED;
    }

    if (m->brake_0_1 > 0.05f) {
        permitted_torque_nm = 0.0f; /* Regen is intentionally disabled in v0.4. */
    }

    if (mode == EVPS_MODE_SAFE) {
        permitted_torque_nm = 0.0f;
    } else {
        permitted_torque_nm = min_float(permitted_torque_nm,
                                         request->limits.max_drive_torque_nm);
        if (mode == EVPS_MODE_DEGRADED) {
            permitted_torque_nm *= 0.70f;
        }
    }

    memset(reply, 0, sizeof(*reply));
    reply->header.type = EVPS_MSG_SUPERVISOR_REP;
    reply->header.version = EVPS_PROTOCOL_VERSION;
    reply->header.sequence = request->header.sequence;
    reply->header.timestamp_ns = request->header.timestamp_ns;
    reply->header.message_size = sizeof(*reply);
    reply->header.source_id = EVPS_SOURCE_SUPERVISOR;
    reply->requested_torque_nm = m->requested_motor_torque_nm;
    reply->permitted_torque_nm = permitted_torque_nm;
    reply->mode = mode;
    reply->fault_flags = faults;
    reply->integrity = integrity_report;
}

static int run_server(void)
{
    name_attach_t *attach;
    supervisor_receive_buffer_t incoming;
    struct _msg_info info;
    evps_integrity_state_t integrity_state;

    evps_integrity_init(&integrity_state);
    attach = name_attach(NULL, EVPS_SERVICE_SUPERVISOR, 0);
    if (attach == NULL) {
        perror("[supervisor] name_attach");
        return EXIT_FAILURE;
    }

    printf("[supervisor] v0.4 ready. Service: /dev/name/local/%s\n",
           EVPS_SERVICE_SUPERVISOR);
    printf("[supervisor] Cross-domain residual monitor active (diagnostic-only; no automatic torque action in v0.4).\n");
    fflush(stdout);

    for (;;) {
        rcvid_t rcvid;
        memset(&incoming, 0, sizeof(incoming));
        rcvid = MsgReceive(attach->chid, &incoming, sizeof(incoming), &info);
        if (rcvid == -1) {
            perror("[supervisor] MsgReceive");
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
            info.srcmsglen < (int64_t)sizeof(uint16_t) ||
            !request_header_is_valid(&incoming.request, &info)) {
            MsgError(rcvid, EINVAL);
            continue;
        }

        {
            evps_supervisor_reply_t reply;
            make_supervisor_reply(&incoming.request, &integrity_state, &reply);

            if ((reply.header.sequence % EVPS_LOG_EVERY) == 0u ||
                reply.mode != EVPS_MODE_NORMAL ||
                reply.integrity.persistent_flags != 0u) {
                printf("[supervisor] seq=%lu mode=%s req=%.1fNm permit=%.1fNm local_limit=%.1fNm faults=0x%08lx | T_hat=%.2fC rT=%.2fC rV=%.2fV rPdc=%.1fW rPconv=%.1fW rSOC=%.6f flags=0x%08lx persistent=0x%08lx\n",
                       (unsigned long)reply.header.sequence,
                       evps_mode_name(reply.mode),
                       reply.requested_torque_nm,
                       reply.permitted_torque_nm,
                       incoming.request.limits.max_drive_torque_nm,
                       (unsigned long)reply.fault_flags,
                       (double)reply.integrity.estimated_battery_temperature_c,
                       (double)reply.integrity.thermal_residual_c,
                       (double)reply.integrity.voltage_model_residual_v,
                       (double)reply.integrity.terminal_power_residual_w,
                       (double)reply.integrity.power_conversion_residual_w,
                       (double)reply.integrity.soc_current_residual_0_1,
                       (unsigned long)reply.integrity.immediate_flags,
                       (unsigned long)reply.integrity.persistent_flags);
                fflush(stdout);
            }

            if (MsgReply(rcvid, EOK, &reply, sizeof(reply)) == -1) {
                perror("[supervisor] MsgReply");
                name_detach(attach, 0);
                return EXIT_FAILURE;
            }
        }
    }
}

int main(void)
{
    return run_server();
}
