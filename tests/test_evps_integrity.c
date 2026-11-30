#include <stdio.h>
#include <string.h>

#include "evps_integrity.h"

static int tests_run;
static int tests_failed;

static void check_true(const char *name, int condition)
{
    ++tests_run;
    if (condition) {
        printf("[PASS] %s\n", name);
    } else {
        printf("[FAIL] %s\n", name);
        ++tests_failed;
    }
}

static float sensor_noise(uint32_t sequence)
{
    return ((float)((int)(sequence % 5u) - 2)) * 0.05f;
}

static void fill_nominal_measurement(evps_measurement_t *m,
                                     float soc,
                                     float true_temperature_c,
                                     float current_a,
                                     uint32_t sequence)
{
    float ocv = evps_battery_ocv_from_soc(soc);
    float resistance = evps_battery_resistance_from_temperature(true_temperature_c);
    float terminal_v = ocv - current_a * resistance;
    float terminal_power = terminal_v * current_a;

    memset(m, 0, sizeof(*m));
    m->dt_s = EVPS_LOGICAL_DT_S;
    m->vehicle_speed_mps = 12.0f;
    m->accelerator_0_1 = 0.35f;
    m->brake_0_1 = 0.0f;
    m->battery_soc_0_1 = soc;
    m->battery_voltage_v = terminal_v;
    m->battery_current_a = current_a;
    m->battery_terminal_power_w = terminal_power;
    m->battery_temperature_reported_c = true_temperature_c + sensor_noise(sequence);
    m->motor_speed_rad_s = 700.0f;
    m->motor_mechanical_power_w = terminal_power * EVPS_MOTOR_INVERTER_EFFICIENCY;
    m->motor_temperature_c = 45.0f;
    m->requested_motor_torque_nm = 77.0f;
}

int main(void)
{
    evps_integrity_state_t state;
    evps_integrity_report_t report;
    evps_measurement_t measurement;
    float true_soc = 0.80f;
    float true_temperature_c = EVPS_BATTERY_AMBIENT_TEMP_C;
    float current_a = 0.0f;
    uint32_t sequence;
    int nominal_flags_seen = 0;

    evps_integrity_init(&state);
    memset(&report, 0, sizeof(report));

    /* Nominal deterministic 10,000-cycle trace. The observer intentionally
     * differs from the plant parameters and must remain inside nominal bands. */
    for (sequence = 1u; sequence <= 10000u; ++sequence) {
        float resistance;
        fill_nominal_measurement(&measurement, true_soc,
                                 true_temperature_c, current_a, sequence);

        if (evps_integrity_update(&state, &measurement, sequence, &report) != 0) {
            nominal_flags_seen = 1;
            break;
        }
        if (report.persistent_flags != 0u) nominal_flags_seen = 1;

        resistance = evps_battery_resistance_from_temperature(true_temperature_c);
        true_soc -= (current_a * EVPS_LOGICAL_DT_S) /
                    (EVPS_BATTERY_CAPACITY_AH * 3600.0f);
        if (evps_battery_thermal_step(true_temperature_c, current_a,
                                      resistance, EVPS_LOGICAL_DT_S,
                                      &true_temperature_c) != 0) {
            nominal_flags_seen = 1;
            break;
        }
        /* A constant 100 A propulsion/discharge current after the first sample. */
        current_a = 100.0f;
    }

    check_true("nominal 10,000-sample trace does not create persistent integrity flags",
               nominal_flags_seen == 0);
    check_true("observer estimate remains finite and within nominal temperature range",
               evps_float_is_finite(report.estimated_battery_temperature_c) &&
               report.estimated_battery_temperature_c > 24.0f &&
               report.estimated_battery_temperature_c < 27.0f);
    check_true("nominal thermal residual remains below 1 C threshold",
               (report.thermal_residual_c < 1.0f) &&
               (report.thermal_residual_c > -1.0f));
    check_true("nominal voltage-model residual remains below threshold",
               (report.voltage_model_residual_v < EVPS_RESIDUAL_VOLTAGE_LIMIT_V) &&
               (report.voltage_model_residual_v > -EVPS_RESIDUAL_VOLTAGE_LIMIT_V));

    /* A persistent temperature sensor under-reporting fault should be visible
     * in the thermal residual and become persistent after the debounce count. */
    evps_integrity_init(&state);
    true_soc = 0.80f;
    true_temperature_c = EVPS_BATTERY_AMBIENT_TEMP_C;
    current_a = 100.0f;
    for (sequence = 1u; sequence <= 20u; ++sequence) {
        fill_nominal_measurement(&measurement, true_soc,
                                 true_temperature_c, current_a, sequence);
        if (sequence >= 5u) measurement.battery_temperature_reported_c -= 8.0f;
        (void)evps_integrity_update(&state, &measurement, sequence, &report);
        true_soc -= (current_a * EVPS_LOGICAL_DT_S) /
                    (EVPS_BATTERY_CAPACITY_AH * 3600.0f);
        (void)evps_battery_thermal_step(true_temperature_c, current_a,
            evps_battery_resistance_from_temperature(true_temperature_c),
            EVPS_LOGICAL_DT_S, &true_temperature_c);
    }
    check_true("8 C temperature under-reporting creates thermal residual flag",
               (report.immediate_flags & EVPS_INTEGRITY_THERMAL_RESIDUAL) != 0u);
    check_true("thermal residual is marked persistent after three samples",
               (report.persistent_flags & EVPS_INTEGRITY_THERMAL_RESIDUAL) != 0u);
    check_true("negative thermal residual identifies under-reporting direction",
               report.thermal_residual_c < -5.0f);

    /* A corrupted motor-power channel should trigger the electromechanical
     * power-conversion residual after the configured persistence interval. */
    evps_integrity_init(&state);
    true_soc = 0.80f;
    true_temperature_c = EVPS_BATTERY_AMBIENT_TEMP_C;
    for (sequence = 1u; sequence <= 8u; ++sequence) {
        fill_nominal_measurement(&measurement, true_soc,
                                 true_temperature_c, 100.0f, sequence);
        if (sequence >= 4u) measurement.motor_mechanical_power_w += 3000.0f;
        (void)evps_integrity_update(&state, &measurement, sequence, &report);
    }
    check_true("power-conversion inconsistency sets immediate flag",
               (report.immediate_flags & EVPS_INTEGRITY_POWER_CONVERSION) != 0u);
    check_true("power-conversion inconsistency becomes persistent",
               (report.persistent_flags & EVPS_INTEGRITY_POWER_CONVERSION) != 0u);

    /* A voltage channel offset should be detected by the independent battery
     * electrical model even though the value remains within broad range checks. */
    evps_integrity_init(&state);
    true_soc = 0.80f;
    true_temperature_c = EVPS_BATTERY_AMBIENT_TEMP_C;
    for (sequence = 1u; sequence <= 8u; ++sequence) {
        fill_nominal_measurement(&measurement, true_soc,
                                 true_temperature_c, 100.0f, sequence);
        if (sequence >= 4u) measurement.battery_voltage_v -= 5.0f;
        (void)evps_integrity_update(&state, &measurement, sequence, &report);
    }
    check_true("5 V in-range voltage bias sets voltage-model flag",
               (report.immediate_flags & EVPS_INTEGRITY_VOLTAGE_MODEL) != 0u);
    check_true("voltage-model residual becomes persistent",
               (report.persistent_flags & EVPS_INTEGRITY_VOLTAGE_MODEL) != 0u);

    /* A terminal-power channel inconsistency should be separated from the
     * motor/DC conversion residual. */
    evps_integrity_init(&state);
    for (sequence = 1u; sequence <= 8u; ++sequence) {
        fill_nominal_measurement(&measurement, 0.80f, 25.0f, 100.0f, sequence);
        if (sequence >= 4u) measurement.battery_terminal_power_w += 500.0f;
        (void)evps_integrity_update(&state, &measurement, sequence, &report);
    }
    check_true("terminal-power vs V*I inconsistency sets immediate flag",
               (report.immediate_flags & EVPS_INTEGRITY_TERMINAL_POWER) != 0u);
    check_true("terminal-power inconsistency becomes persistent",
               (report.persistent_flags & EVPS_INTEGRITY_TERMINAL_POWER) != 0u);

    /* Inject a small cumulative SOC-channel drift while leaving current at its
     * nominal value. The residual is delta-SOC minus coulomb-counted delta. */
    evps_integrity_init(&state);
    {
        float reported_soc = 0.80f;
        for (sequence = 1u; sequence <= 8u; ++sequence) {
            fill_nominal_measurement(&measurement, reported_soc,
                                     25.0f, 100.0f, sequence);
            if (sequence > 1u) {
                reported_soc -= (100.0f * EVPS_LOGICAL_DT_S) /
                    (EVPS_BATTERY_CAPACITY_AH * 3600.0f);
                reported_soc -= 0.0001f; /* imposed per-sample SOC drift */
                measurement.battery_soc_0_1 = reported_soc;
            }
            (void)evps_integrity_update(&state, &measurement, sequence, &report);
        }
    }
    check_true("cumulative SOC/current inconsistency sets immediate flag",
               (report.immediate_flags & EVPS_INTEGRITY_SOC_CURRENT) != 0u);
    check_true("SOC/current inconsistency becomes persistent",
               (report.persistent_flags & EVPS_INTEGRITY_SOC_CURRENT) != 0u);

    /* A large sequence discontinuity is surfaced explicitly; the observer
     * does not extrapolate its state across a missing interval. */
    evps_integrity_init(&state);
    fill_nominal_measurement(&measurement, 0.80f, 25.0f, 0.0f, 1u);
    (void)evps_integrity_update(&state, &measurement, 1u, &report);
    fill_nominal_measurement(&measurement, 0.80f, 25.0f, 0.0f, 20u);
    (void)evps_integrity_update(&state, &measurement, 20u, &report);
    check_true("sample sequence discontinuity is reported",
               (report.immediate_flags & EVPS_INTEGRITY_SEQUENCE_GAP) != 0u);

    printf("\nIntegrity tests run: %d, passed: %d, failed: %d\n",
           tests_run, tests_run - tests_failed, tests_failed);
    return (tests_failed == 0) ? 0 : 1;
}
