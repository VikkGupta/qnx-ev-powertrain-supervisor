/*
 * EVPS Process 1: simplified EV plant and orchestration client.
 *
 * Owns the hidden simulated physical state, publishes sensor-visible snapshots,
 * requests local limits, asks the supervisor for a permitted torque command,
 * and applies that command to the next logical plant step.
 *
 * The simulation uses a 10 ms logical step but runs as fast as the synchronous
 * IPC loop allows. Wall-clock 100 Hz scheduling is a later milestone.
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

typedef struct {
    float vehicle_speed_mps;
    float battery_soc_0_1;
    float battery_temperature_true_c; /* Evaluator-only ground truth. Never transmitted. */
    float battery_voltage_v;
    float battery_current_a;
    float motor_temperature_c;
    float applied_torque_nm;
} plant_state_t;

static uint64_t monotonic_now_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
        return 0ULL;
    }
    return ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
}

static float accelerator_for_cycle(uint32_t cycle)
{
    if (cycle < 25u) return 0.20f;
    if (cycle < 50u) return 0.50f;
    if (cycle < 75u) return 0.80f;
    return 0.35f;
}

static float clamp_nonnegative(float value)
{
    return (value < 0.0f) ? 0.0f : value;
}

static void update_sensor_snapshot(const plant_state_t *state,
                                   uint32_t sequence,
                                   evps_measurement_t *m)
{
    const float wheel_radius_m = 0.31f;
    const float gear_ratio = 9.0f;
    float motor_speed_rad_s;
    float sensor_noise_c;

    memset(m, 0, sizeof(*m));
    m->dt_s = EVPS_LOGICAL_DT_S;
    m->vehicle_speed_mps = state->vehicle_speed_mps;
    m->accelerator_0_1 = accelerator_for_cycle(sequence - 1u);
    m->brake_0_1 = 0.0f;
    m->battery_soc_0_1 = state->battery_soc_0_1;

    motor_speed_rad_s = (state->vehicle_speed_mps / wheel_radius_m) * gear_ratio;
    m->motor_speed_rad_s = motor_speed_rad_s;
    m->motor_temperature_c = state->motor_temperature_c;

    m->battery_current_a = state->battery_current_a;
    m->battery_voltage_v = state->battery_voltage_v;

    /* Deterministic small sensor noise, repeated every five samples. */
    sensor_noise_c = ((float)((int)(sequence % 5u) - 2)) * 0.05f;
    m->battery_temperature_reported_c =
        state->battery_temperature_true_c + sensor_noise_c;

    m->requested_motor_torque_nm = m->accelerator_0_1 *
                                   EVPS_MAX_MOTOR_TORQUE_NM;
}

static void apply_plant_step(plant_state_t *state,
                             const evps_measurement_t *m,
                             float applied_torque_nm)
{
    const float mass_kg = 1800.0f;
    const float gravity_mps2 = 9.81f;
    const float rolling_resistance = 0.012f;
    const float drag_area_m2 = 0.65f;
    const float air_density_kg_m3 = 1.225f;
    const float wheel_radius_m = 0.31f;
    const float gear_ratio = 9.0f;
    const float drivetrain_efficiency = 0.95f;
    const float battery_capacity_ah = 180.0f;
    const float thermal_capacity_j_per_k = 35000.0f;
    const float cooling_w_per_k = 8.0f;
    float motor_speed_rad_s;
    float tractive_force_n;
    float road_load_n;
    float acceleration_mps2;
    float mechanical_power_w;
    float battery_power_w;
    float open_circuit_voltage_v;
    float resistance_ohm;
    float battery_current_a;
    float heat_generation_w;
    float cooling_w;
    float temperature_rate_c_per_s;

    motor_speed_rad_s = (state->vehicle_speed_mps / wheel_radius_m) * gear_ratio;
    tractive_force_n = (applied_torque_nm * gear_ratio *
                        drivetrain_efficiency) / wheel_radius_m;
    road_load_n = (mass_kg * gravity_mps2 * rolling_resistance) +
                  (0.5f * air_density_kg_m3 * drag_area_m2 *
                   state->vehicle_speed_mps * state->vehicle_speed_mps);
    acceleration_mps2 = (tractive_force_n - road_load_n) / mass_kg;

    state->vehicle_speed_mps += acceleration_mps2 * m->dt_s;
    state->vehicle_speed_mps = clamp_nonnegative(state->vehicle_speed_mps);

    mechanical_power_w = applied_torque_nm * motor_speed_rad_s;
    battery_power_w = mechanical_power_w / 0.88f;
    open_circuit_voltage_v = 330.0f + (50.0f * state->battery_soc_0_1);
    resistance_ohm = 0.055f * (1.0f + 0.008f *
                              (state->battery_temperature_true_c - 25.0f));
    if (resistance_ohm < 0.02f) resistance_ohm = 0.02f;

    battery_current_a = battery_power_w / open_circuit_voltage_v;
    state->battery_voltage_v = open_circuit_voltage_v -
                               (battery_current_a * resistance_ohm);
    state->battery_current_a = battery_current_a;

    state->battery_soc_0_1 -= (battery_current_a * m->dt_s) /
                              (battery_capacity_ah * 3600.0f);
    if (state->battery_soc_0_1 < 0.0f) state->battery_soc_0_1 = 0.0f;

    heat_generation_w = battery_current_a * battery_current_a * resistance_ohm;
    cooling_w = cooling_w_per_k *
                (state->battery_temperature_true_c - 25.0f);
    temperature_rate_c_per_s = (heat_generation_w - cooling_w) /
                               thermal_capacity_j_per_k;
    state->battery_temperature_true_c += temperature_rate_c_per_s * m->dt_s;

    /* Simple lumped motor-temperature model for the first integration slice. */
    state->motor_temperature_c +=
        ((0.0008f * (applied_torque_nm * applied_torque_nm)) -
         (0.08f * (state->motor_temperature_c - 25.0f))) * m->dt_s;

    state->applied_torque_nm = applied_torque_nm;
}

static int send_limits_request(int coid,
                               uint32_t sequence,
                               uint64_t timestamp_ns,
                               const evps_measurement_t *measurement,
                               evps_limits_reply_t *reply)
{
    evps_limits_request_t request;
    long send_status;

    memset(&request, 0, sizeof(request));
    memset(reply, 0, sizeof(*reply));

    request.header.type = EVPS_MSG_LIMITS_REQUEST;
    request.header.version = EVPS_PROTOCOL_VERSION;
    request.header.sequence = sequence;
    request.header.timestamp_ns = timestamp_ns;
    request.header.message_size = sizeof(request);
    request.header.source_id = EVPS_SOURCE_PLANT;
    request.measurement = *measurement;

    send_status = MsgSend(coid, &request, sizeof(request), reply, sizeof(*reply));
    if (send_status == -1) {
        perror("[plant] MsgSend to powertrain_limits");
        return -1;
    }
    if (send_status != EOK ||
        reply->header.type != EVPS_MSG_LIMITS_REPLY ||
        reply->header.version != EVPS_PROTOCOL_VERSION ||
        reply->header.sequence != sequence ||
        reply->header.timestamp_ns != timestamp_ns ||
        reply->header.message_size != sizeof(*reply) ||
        reply->header.source_id != EVPS_SOURCE_LIMITS) {
        fprintf(stderr, "[plant] Invalid powertrain-limits reply at seq=%lu\n",
                (unsigned long)sequence);
        return -1;
    }

    return 0;
}

static int send_supervisor_request(int coid,
                                   uint32_t sequence,
                                   uint64_t timestamp_ns,
                                   const evps_measurement_t *measurement,
                                   const evps_limits_reply_t *limits,
                                   evps_supervisor_reply_t *reply)
{
    evps_supervisor_request_t request;
    long send_status;

    memset(&request, 0, sizeof(request));
    memset(reply, 0, sizeof(*reply));

    request.header.type = EVPS_MSG_SUPERVISOR_REQ;
    request.header.version = EVPS_PROTOCOL_VERSION;
    request.header.sequence = sequence;
    request.header.timestamp_ns = timestamp_ns;
    request.header.message_size = sizeof(request);
    request.header.source_id = EVPS_SOURCE_PLANT;
    request.measurement = *measurement;
    request.limits = *limits;

    send_status = MsgSend(coid, &request, sizeof(request), reply, sizeof(*reply));
    if (send_status == -1) {
        perror("[plant] MsgSend to vehicle_supervisor");
        return -1;
    }
    if (send_status != EOK ||
        reply->header.type != EVPS_MSG_SUPERVISOR_REP ||
        reply->header.version != EVPS_PROTOCOL_VERSION ||
        reply->header.sequence != sequence ||
        reply->header.timestamp_ns != timestamp_ns ||
        reply->header.message_size != sizeof(*reply) ||
        reply->header.source_id != EVPS_SOURCE_SUPERVISOR) {
        fprintf(stderr, "[plant] Invalid supervisor reply at seq=%lu\n",
                (unsigned long)sequence);
        return -1;
    }

    if (!evps_float_is_finite(reply->permitted_torque_nm) ||
        reply->permitted_torque_nm < 0.0f ||
        reply->permitted_torque_nm > EVPS_MAX_MOTOR_TORQUE_NM) {
        fprintf(stderr, "[plant] Supervisor returned out-of-range torque at seq=%lu\n",
                (unsigned long)sequence);
        return -1;
    }

    return 0;
}

static int send_torque_accept_request(int coid,
                                      uint32_t sequence,
                                      uint64_t timestamp_ns,
                                      const evps_measurement_t *measurement,
                                      float supervisor_permitted_torque_nm,
                                      evps_torque_accept_reply_t *reply)
{
    evps_torque_accept_request_t request;
    long send_status;

    memset(&request, 0, sizeof(request));
    memset(reply, 0, sizeof(*reply));

    request.header.type = EVPS_MSG_TORQUE_ACCEPT_REQUEST;
    request.header.version = EVPS_PROTOCOL_VERSION;
    request.header.sequence = sequence;
    request.header.timestamp_ns = timestamp_ns;
    request.header.message_size = sizeof(request);
    request.header.source_id = EVPS_SOURCE_PLANT;
    request.measurement = *measurement;
    request.supervisor_permitted_torque_nm = supervisor_permitted_torque_nm;

    send_status = MsgSend(coid, &request, sizeof(request), reply, sizeof(*reply));
    if (send_status == -1) {
        perror("[plant] MsgSend torque acceptance to powertrain_limits");
        return -1;
    }
    if (send_status != EOK ||
        reply->header.type != EVPS_MSG_TORQUE_ACCEPT_REPLY ||
        reply->header.version != EVPS_PROTOCOL_VERSION ||
        reply->header.sequence != sequence ||
        reply->header.timestamp_ns != timestamp_ns ||
        reply->header.message_size != sizeof(*reply) ||
        reply->header.source_id != EVPS_SOURCE_LIMITS ||
        !evps_float_is_finite(reply->locally_accepted_torque_nm) ||
        reply->locally_accepted_torque_nm < 0.0f ||
        reply->locally_accepted_torque_nm > supervisor_permitted_torque_nm ||
        reply->locally_accepted_torque_nm > reply->local_max_torque_nm) {
        fprintf(stderr, "[plant] Invalid local torque-acceptance reply at seq=%lu\n",
                (unsigned long)sequence);
        return -1;
    }

    return 0;
}

int main(int argc, char **argv)
{
    int limits_coid;
    int supervisor_coid;
    uint32_t cycles = EVPS_DEFAULT_CYCLES;
    uint32_t sequence;
    plant_state_t state;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [number_of_cycles]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        int requested_cycles = atoi(argv[1]);
        if (requested_cycles < 1 || requested_cycles > 10000) {
            fprintf(stderr, "Cycles must be between 1 and 10000.\n");
            return EXIT_FAILURE;
        }
        cycles = (uint32_t)requested_cycles;
    }

    limits_coid = name_open(EVPS_SERVICE_LIMITS, 0);
    if (limits_coid == -1) {
        perror("[plant] Cannot connect to powertrain_limits; start it first");
        return EXIT_FAILURE;
    }

    supervisor_coid = name_open(EVPS_SERVICE_SUPERVISOR, 0);
    if (supervisor_coid == -1) {
        perror("[plant] Cannot connect to vehicle_supervisor; start it first");
        name_close(limits_coid);
        return EXIT_FAILURE;
    }

    memset(&state, 0, sizeof(state));
    state.vehicle_speed_mps = 0.0f;
    state.battery_soc_0_1 = 0.80f;
    state.battery_temperature_true_c = 25.0f;
    state.battery_voltage_v = 370.0f;
    state.battery_current_a = 0.0f;
    state.motor_temperature_c = 35.0f;
    state.applied_torque_nm = 0.0f;

    printf("[plant] Connected to limits and supervisor services.\n");
    printf("[plant] Running %lu logical cycles at dt=%.3f s.\n",
           (unsigned long)cycles, EVPS_LOGICAL_DT_S);
    printf("time_s,seq,speed_mps,battery_soc,temp_reported_c,current_a,requested_nm,supervisor_permitted_nm,local_accepted_nm,local_limit_nm,mode\n");
    fflush(stdout);

    for (sequence = 1u; sequence <= cycles; ++sequence) {
        evps_measurement_t measurement;
        evps_limits_reply_t limits;
        evps_supervisor_reply_t command;
        evps_torque_accept_reply_t acceptance;
        uint64_t timestamp_ns = monotonic_now_ns();
        float applied_torque_nm;

        if (timestamp_ns == 0ULL) {
            fprintf(stderr, "[plant] clock_gettime(CLOCK_MONOTONIC) failed.\n");
            name_close(supervisor_coid);
            name_close(limits_coid);
            return EXIT_FAILURE;
        }

        update_sensor_snapshot(&state, sequence, &measurement);

        if (send_limits_request(limits_coid, sequence, timestamp_ns,
                                &measurement, &limits) != 0) {
            name_close(supervisor_coid);
            name_close(limits_coid);
            return EXIT_FAILURE;
        }

        if (send_supervisor_request(supervisor_coid, sequence, timestamp_ns,
                                    &measurement, &limits, &command) != 0) {
            name_close(supervisor_coid);
            name_close(limits_coid);
            return EXIT_FAILURE;
        }

        if (send_torque_accept_request(limits_coid, sequence, timestamp_ns,
                                       &measurement, command.permitted_torque_nm,
                                       &acceptance) != 0) {
            name_close(supervisor_coid);
            name_close(limits_coid);
            return EXIT_FAILURE;
        }

        applied_torque_nm = acceptance.locally_accepted_torque_nm;
        apply_plant_step(&state, &measurement, applied_torque_nm);

        if ((sequence % EVPS_LOG_EVERY) == 0u || sequence == 1u || sequence == cycles) {
            printf("%.2f,%lu,%.3f,%.4f,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%s\n",
                   (double)(sequence * EVPS_LOGICAL_DT_S),
                   (unsigned long)sequence,
                   (double)measurement.vehicle_speed_mps,
                   (double)measurement.battery_soc_0_1,
                   (double)measurement.battery_temperature_reported_c,
                   (double)measurement.battery_current_a,
                   (double)measurement.requested_motor_torque_nm,
                   (double)command.permitted_torque_nm,
                   (double)acceptance.locally_accepted_torque_nm,
                   (double)acceptance.local_max_torque_nm,
                   evps_mode_name(command.mode));
            fflush(stdout);
        }
    }

    name_close(supervisor_coid);
    name_close(limits_coid);

    printf("[plant] Simulation complete. Final speed=%.3f m/s, SOC=%.4f, true battery temp=%.2f C.\n",
           (double)state.vehicle_speed_mps,
           (double)state.battery_soc_0_1,
           (double)state.battery_temperature_true_c);
    printf("[plant] Note: true temperature is printed for experiment evaluation only; it is not sent to the controllers.\n");
    return EXIT_SUCCESS;
}
