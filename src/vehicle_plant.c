/*
 * EVPS Process 1: simplified EV plant and orchestration client.
 *
 * Retained v0.3 physical-model changes:
 * - Uses the shared motor/inverter efficiency constant from evps_model.h.
 * - Solves battery terminal power consistently with Vt = OCV - I*R0 and
 *   Pterminal = Vt*I (rather than approximating I = P/OCV).
 * - Uses a full-pack-equivalent lumped thermal capacity.
 * - Publishes terminal electrical power and motor mechanical power as
 *   diagnostic measurement channels.
 *
 * The 10 ms step is logical simulation time. The loop is not paced to wall
 * clock and is not a hard-real-time 100 Hz controller.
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
#include "evps_model.h"

typedef struct {
    float vehicle_speed_mps;
    float battery_soc_0_1;
    float battery_temperature_true_c; /* Evaluator-only ground truth. Never transmitted. */
    float battery_open_circuit_voltage_v;
    float battery_voltage_v;
    float battery_current_a;
    float battery_terminal_power_w;
    float battery_internal_loss_power_w; /* Evaluator-only model quantity. */
    float motor_speed_rad_s;
    float motor_mechanical_power_w;
    float motor_inverter_loss_power_w; /* Evaluator-only model quantity. */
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
    float sensor_noise_c;

    memset(m, 0, sizeof(*m));
    m->dt_s = EVPS_LOGICAL_DT_S;
    m->vehicle_speed_mps = state->vehicle_speed_mps;
    m->accelerator_0_1 = accelerator_for_cycle(sequence - 1u);
    m->brake_0_1 = 0.0f;
    m->battery_soc_0_1 = state->battery_soc_0_1;
    m->motor_speed_rad_s = state->motor_speed_rad_s;
    m->motor_temperature_c = state->motor_temperature_c;
    m->battery_current_a = state->battery_current_a;
    m->battery_voltage_v = state->battery_voltage_v;
    m->battery_terminal_power_w = state->battery_terminal_power_w;
    m->motor_mechanical_power_w = state->motor_mechanical_power_w;

    /* Deterministic small sensor noise, repeated every five samples. */
    sensor_noise_c = ((float)((int)(sequence % 5u) - 2)) * 0.05f;
    m->battery_temperature_reported_c =
        state->battery_temperature_true_c + sensor_noise_c;

    m->requested_motor_torque_nm = m->accelerator_0_1 *
                                   EVPS_MAX_MOTOR_TORQUE_NM;
}

static int apply_plant_step(plant_state_t *state,
                            const evps_measurement_t *m,
                            float applied_torque_nm)
{
    float tractive_force_n;
    float road_load_n;
    float acceleration_mps2;
    float motor_speed_rad_s;
    float motor_mechanical_power_w;
    float battery_terminal_power_request_w;
    float open_circuit_voltage_v;
    float resistance_ohm;
    float battery_current_a;
    float battery_terminal_voltage_v;
    float battery_terminal_power_w;
    float battery_internal_loss_w;
    float motor_inverter_loss_w;
    float next_battery_temperature_c;

    tractive_force_n = (applied_torque_nm * EVPS_FINAL_DRIVE_RATIO *
                        EVPS_DRIVETRAIN_EFFICIENCY) / EVPS_WHEEL_RADIUS_M;
    road_load_n = (EVPS_VEHICLE_MASS_KG * EVPS_GRAVITY_M_PER_S2 *
                   EVPS_ROLLING_RESISTANCE_COEFF) +
                  (0.5f * EVPS_AIR_DENSITY_KG_PER_M3 * EVPS_DRAG_AREA_M2 *
                   state->vehicle_speed_mps * state->vehicle_speed_mps);
    acceleration_mps2 = (tractive_force_n - road_load_n) / EVPS_VEHICLE_MASS_KG;

    state->vehicle_speed_mps += acceleration_mps2 * m->dt_s;
    state->vehicle_speed_mps = clamp_nonnegative(state->vehicle_speed_mps);

    /* Use the updated vehicle speed as the end-of-step motor operating point. */
    motor_speed_rad_s = (state->vehicle_speed_mps / EVPS_WHEEL_RADIUS_M) *
                        EVPS_FINAL_DRIVE_RATIO;
    motor_mechanical_power_w =
        evps_motor_mechanical_power_w(applied_torque_nm, motor_speed_rad_s);
    battery_terminal_power_request_w =
        evps_battery_terminal_power_from_motor_power(motor_mechanical_power_w);

    open_circuit_voltage_v = evps_battery_ocv_from_soc(state->battery_soc_0_1);
    resistance_ohm =
        evps_battery_resistance_from_temperature(state->battery_temperature_true_c);

    if (evps_battery_solve_terminal_power(battery_terminal_power_request_w,
                                          open_circuit_voltage_v,
                                          resistance_ohm,
                                          &battery_current_a,
                                          &battery_terminal_voltage_v) != 0) {
        fprintf(stderr,
                "[plant] Battery Thevenin solve failed: P=%.2f W OCV=%.2f V R0=%.5f ohm\n",
                (double)battery_terminal_power_request_w,
                (double)open_circuit_voltage_v,
                (double)resistance_ohm);
        return -1;
    }

    battery_terminal_power_w = battery_terminal_voltage_v * battery_current_a;
    battery_internal_loss_w = battery_current_a * battery_current_a * resistance_ohm;
    motor_inverter_loss_w = battery_terminal_power_w - motor_mechanical_power_w;

    /* Coulomb counting: positive current means battery discharge. */
    state->battery_soc_0_1 -=
        (battery_current_a * m->dt_s) /
        (EVPS_BATTERY_CAPACITY_AH * 3600.0f);
    if (state->battery_soc_0_1 < 0.0f) state->battery_soc_0_1 = 0.0f;

    if (evps_battery_thermal_step(state->battery_temperature_true_c,
                                  battery_current_a,
                                  resistance_ohm,
                                  m->dt_s,
                                  &next_battery_temperature_c) != 0) {
        fprintf(stderr, "[plant] Battery thermal update failed at dt=%.4f s.\n",
                (double)m->dt_s);
        return -1;
    }

    state->battery_temperature_true_c = next_battery_temperature_c;
    state->battery_open_circuit_voltage_v = open_circuit_voltage_v;
    state->battery_voltage_v = battery_terminal_voltage_v;
    state->battery_current_a = battery_current_a;
    state->battery_terminal_power_w = battery_terminal_power_w;
    state->battery_internal_loss_power_w = battery_internal_loss_w;
    state->motor_speed_rad_s = motor_speed_rad_s;
    state->motor_mechanical_power_w = motor_mechanical_power_w;
    state->motor_inverter_loss_power_w = motor_inverter_loss_w;

    /* Simple lumped motor-temperature model retained from v0.2. */
    state->motor_temperature_c +=
        ((EVPS_MOTOR_HEAT_COEFF_W_PER_NM2 *
          (applied_torque_nm * applied_torque_nm)) -
         (EVPS_MOTOR_COOLING_COEFF_PER_S *
          (state->motor_temperature_c - EVPS_BATTERY_AMBIENT_TEMP_C))) * m->dt_s;

    state->applied_torque_nm = applied_torque_nm;
    return 0;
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
        !evps_float_is_finite(reply->local_max_torque_nm) ||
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
    state.battery_temperature_true_c = EVPS_BATTERY_AMBIENT_TEMP_C;
    state.battery_open_circuit_voltage_v =
        evps_battery_ocv_from_soc(state.battery_soc_0_1);
    state.battery_voltage_v = state.battery_open_circuit_voltage_v;
    state.battery_current_a = 0.0f;
    state.motor_temperature_c = 35.0f;
    state.applied_torque_nm = 0.0f;

    printf("[plant] Connected to limits and supervisor services.\n");
    printf("[plant] v0.4 running %lu logical cycles at dt=%.3f s.\n",
           (unsigned long)cycles, EVPS_LOGICAL_DT_S);
    printf("time_s,seq,speed_mps,soc,temp_true_c,temp_reported_c,ocv_v,terminal_v,current_a,battery_terminal_power_w,motor_mechanical_power_w,battery_i2r_loss_w,motor_inverter_loss_w,requested_nm,supervisor_permitted_nm,local_accepted_nm,local_limit_nm,limit_flags,power_status,mode,observer_temp_c,r_thermal_c,r_voltage_v,r_terminal_power_w,r_power_conversion_w,r_soc_fraction,integrity_now,integrity_persistent\n");
    fflush(stdout);

    for (sequence = 1u; sequence <= cycles; ++sequence) {
        evps_measurement_t measurement;
        evps_limits_reply_t limits;
        evps_supervisor_reply_t command;
        evps_torque_accept_reply_t acceptance;
        uint64_t timestamp_ns = monotonic_now_ns();
        float applied_torque_nm;
        float true_temperature_at_sample_c;
        float ocv_at_sample_v;
        float battery_i2r_loss_at_sample_w;
        float motor_inverter_loss_at_sample_w;
        const char *power_status;

        if (timestamp_ns == 0ULL) {
            fprintf(stderr, "[plant] clock_gettime(CLOCK_MONOTONIC) failed.\n");
            name_close(supervisor_coid);
            name_close(limits_coid);
            return EXIT_FAILURE;
        }

        update_sensor_snapshot(&state, sequence, &measurement);
        /* Preserve same-sample evaluator-only state for aligned CSV ground truth. */
        true_temperature_at_sample_c = state.battery_temperature_true_c;
        ocv_at_sample_v = state.battery_open_circuit_voltage_v;
        battery_i2r_loss_at_sample_w = state.battery_internal_loss_power_w;
        motor_inverter_loss_at_sample_w = state.motor_inverter_loss_power_w;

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
        if (apply_plant_step(&state, &measurement, applied_torque_nm) != 0) {
            name_close(supervisor_coid);
            name_close(limits_coid);
            return EXIT_FAILURE;
        }

        power_status = ((acceptance.limit_flags & EVPS_LIMIT_POWER_CAPPED) != 0u)
                       ? "POWER_LIMITED" : "TORQUE_LIMITED";

        if ((sequence % EVPS_LOG_EVERY) == 0u || sequence == 1u || sequence == cycles) {
            printf("%.2f,%lu,%.3f,%.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,0x%08lx,%s,%s,%.2f,%.3f,%.3f,%.2f,%.2f,%.7f,0x%08lx,0x%08lx\n",
                   (double)(sequence * EVPS_LOGICAL_DT_S),
                   (unsigned long)sequence,
                   (double)measurement.vehicle_speed_mps,
                   (double)measurement.battery_soc_0_1,
                   (double)true_temperature_at_sample_c,
                   (double)measurement.battery_temperature_reported_c,
                   (double)ocv_at_sample_v,
                   (double)measurement.battery_voltage_v,
                   (double)measurement.battery_current_a,
                   (double)measurement.battery_terminal_power_w,
                   (double)measurement.motor_mechanical_power_w,
                   (double)battery_i2r_loss_at_sample_w,
                   (double)motor_inverter_loss_at_sample_w,
                   (double)measurement.requested_motor_torque_nm,
                   (double)command.permitted_torque_nm,
                   (double)acceptance.locally_accepted_torque_nm,
                   (double)acceptance.local_max_torque_nm,
                   (unsigned long)acceptance.limit_flags,
                   power_status,
                   evps_mode_name(command.mode),
                   (double)command.integrity.estimated_battery_temperature_c,
                   (double)command.integrity.thermal_residual_c,
                   (double)command.integrity.voltage_model_residual_v,
                   (double)command.integrity.terminal_power_residual_w,
                   (double)command.integrity.power_conversion_residual_w,
                   (double)command.integrity.soc_current_residual_0_1,
                   (unsigned long)command.integrity.immediate_flags,
                   (unsigned long)command.integrity.persistent_flags);
            fflush(stdout);
        }
    }

    name_close(supervisor_coid);
    name_close(limits_coid);

    printf("[plant] Simulation complete. Final speed=%.3f m/s (%.1f km/h), SOC=%.4f, true battery temp=%.2f C.\n",
           (double)state.vehicle_speed_mps,
           (double)(state.vehicle_speed_mps * 3.6f),
           (double)state.battery_soc_0_1,
           (double)state.battery_temperature_true_c);
    printf("[plant] Final battery terminal power=%.1f W; motor mechanical power=%.1f W; internal I2R loss=%.1f W.\n",
           (double)state.battery_terminal_power_w,
           (double)state.motor_mechanical_power_w,
           (double)state.battery_internal_loss_power_w);
    printf("[plant] Ground-truth temperature and internal losses are evaluator-only; they are not sent to controller processes.\n");
    printf("[plant] Supervisor residual telemetry is diagnostic-only in v0.4; it does not automatically change torque.\n");

    return EXIT_SUCCESS;
}
