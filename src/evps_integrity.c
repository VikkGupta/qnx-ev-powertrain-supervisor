#include <stdint.h>
#include <string.h>

#include "evps_integrity.h"

static float abs_float(float value)
{
    return (value < 0.0f) ? -value : value;
}

static uint32_t update_persistence(uint32_t *counter,
                                   int exceeded,
                                   uint32_t flag)
{
    if (exceeded) {
        if (*counter < EVPS_RESIDUAL_PERSISTENCE_SAMPLES) {
            ++(*counter);
        }
    } else {
        *counter = 0u;
    }

    return (*counter >= EVPS_RESIDUAL_PERSISTENCE_SAMPLES) ? flag : 0u;
}

static float observer_resistance_ohm(float temperature_c)
{
    float resistance = EVPS_OBSERVER_R0_AT_25C_OHM *
        (1.0f + EVPS_OBSERVER_R_TEMP_COEFF_PER_C *
         (temperature_c - EVPS_OBSERVER_AMBIENT_TEMP_C));

    if (resistance < 0.02f) resistance = 0.02f;
    if (resistance > 0.20f) resistance = 0.20f;
    return resistance;
}

static int advance_thermal_observer(evps_integrity_state_t *state,
                                   const evps_measurement_t *m,
                                   float interval_s)
{
    double resistance_ohm;
    double heat_w;
    double cooling_w;
    double delta_temp_c;
    double next_temp_c;

    resistance_ohm = (double)observer_resistance_ohm(
        state->estimated_battery_temperature_c);
    heat_w = (double)m->battery_current_a * (double)m->battery_current_a *
             resistance_ohm;
    cooling_w = (double)EVPS_OBSERVER_COOLING_W_PER_K *
        ((double)state->estimated_battery_temperature_c -
         (double)EVPS_OBSERVER_AMBIENT_TEMP_C);
    delta_temp_c = ((heat_w - cooling_w) /
                    (double)EVPS_OBSERVER_THERMAL_CAPACITY_J_PER_K) *
                   (double)interval_s;
    next_temp_c = (double)state->estimated_battery_temperature_c + delta_temp_c;

    if (next_temp_c < -40.0 || next_temp_c > 150.0) return -1;
    state->estimated_battery_temperature_c = (float)next_temp_c;
    return 0;
}

void evps_integrity_init(evps_integrity_state_t *state)
{
    if (state == 0) return;
    memset(state, 0, sizeof(*state));
    /* The nominal test profile starts at the documented ambient temperature.
     * Do not initialise from the battery temperature sensor: doing so would
     * make a constant sensor bias invisible to the independent observer. */
    state->estimated_battery_temperature_c = EVPS_OBSERVER_INITIAL_TEMP_C;
}

int evps_integrity_update(evps_integrity_state_t *state,
                          const evps_measurement_t *m,
                          uint32_t sequence,
                          evps_integrity_report_t *report)
{
    uint32_t immediate = 0u;
    uint32_t persistent = 0u;
    uint32_t sequence_delta = 1u;
    float interval_s;
    float ocv_v;
    float estimated_r0_ohm;
    float predicted_terminal_v;
    float predicted_soc;
    float measured_soc_delta;
    float predicted_soc_delta;
    float power_conversion_expected_w;
    int sequence_is_newer = 1;

    if (state == 0 || report == 0 || !evps_measurement_is_valid(m) ||
        sequence == 0u) {
        if (report != 0) {
            memset(report, 0, sizeof(*report));
            report->immediate_flags = EVPS_INTEGRITY_INVALID_SAMPLE;
            report->persistent_flags = EVPS_INTEGRITY_INVALID_SAMPLE;
        }
        return -1;
    }

    memset(report, 0, sizeof(*report));
    interval_s = m->dt_s;

    if (state->initialized == 0u) {
        state->initialized = 1u;
        state->previous_sequence = sequence;
        state->previous_soc_0_1 = m->battery_soc_0_1;
    } else {
        if (sequence <= state->previous_sequence) {
            immediate |= EVPS_INTEGRITY_SEQUENCE_GAP;
            interval_s = 0.0f;
            sequence_is_newer = 0;
        } else {
            sequence_delta = sequence - state->previous_sequence;
            if (sequence_delta != 1u) {
                /* A single latest current value cannot reconstruct an interval
                 * containing missing samples. Flag the gap and rebase history. */
                immediate |= EVPS_INTEGRITY_SEQUENCE_GAP;
                interval_s = 0.0f;
            } else {
                interval_s = m->dt_s;
            }
        }

        /* Avoid silently extrapolating across a long or invalid interval. */
        if (interval_s > 0.10f || interval_s < 0.0f) {
            immediate |= EVPS_INTEGRITY_SEQUENCE_GAP;
            interval_s = 0.0f;
        }

        if (interval_s > 0.0f &&
            advance_thermal_observer(state, m, interval_s) != 0) {
            immediate |= EVPS_INTEGRITY_OBSERVER_INVALID;
        }

        if (interval_s > 0.0f) {
            predicted_soc = state->previous_soc_0_1 -
                ((m->battery_current_a * interval_s) /
                 (EVPS_BATTERY_CAPACITY_AH * 3600.0f));
            measured_soc_delta = m->battery_soc_0_1 - state->previous_soc_0_1;
            predicted_soc_delta = predicted_soc - state->previous_soc_0_1;
            report->soc_current_residual_0_1 =
                measured_soc_delta - predicted_soc_delta;
        }

        if (sequence_is_newer) {
            state->previous_sequence = sequence;
            state->previous_soc_0_1 = m->battery_soc_0_1;
        }
    }

    report->estimated_battery_temperature_c =
        state->estimated_battery_temperature_c;
    report->thermal_residual_c = m->battery_temperature_reported_c -
        state->estimated_battery_temperature_c;

    ocv_v = evps_battery_ocv_from_soc(m->battery_soc_0_1);
    estimated_r0_ohm = observer_resistance_ohm(
        state->estimated_battery_temperature_c);
    predicted_terminal_v = ocv_v -
        (m->battery_current_a * estimated_r0_ohm);
    report->voltage_model_residual_v =
        m->battery_voltage_v - predicted_terminal_v;

    report->terminal_power_residual_w = m->battery_terminal_power_w -
        (m->battery_voltage_v * m->battery_current_a);
    power_conversion_expected_w = m->battery_terminal_power_w *
        EVPS_MOTOR_INVERTER_EFFICIENCY;
    report->power_conversion_residual_w =
        m->motor_mechanical_power_w - power_conversion_expected_w;

    if (abs_float(report->thermal_residual_c) >
        EVPS_RESIDUAL_THERMAL_LIMIT_C) {
        immediate |= EVPS_INTEGRITY_THERMAL_RESIDUAL;
    }
    if (abs_float(report->voltage_model_residual_v) >
        EVPS_RESIDUAL_VOLTAGE_LIMIT_V) {
        immediate |= EVPS_INTEGRITY_VOLTAGE_MODEL;
    }
    if (abs_float(report->terminal_power_residual_w) >
        EVPS_RESIDUAL_TERMINAL_POWER_LIMIT_W) {
        immediate |= EVPS_INTEGRITY_TERMINAL_POWER;
    }
    if (abs_float(report->power_conversion_residual_w) >
        EVPS_RESIDUAL_POWER_CONVERSION_LIMIT_W) {
        immediate |= EVPS_INTEGRITY_POWER_CONVERSION;
    }
    if (interval_s > 0.0f &&
        abs_float(report->soc_current_residual_0_1) >
        EVPS_RESIDUAL_SOC_LIMIT) {
        immediate |= EVPS_INTEGRITY_SOC_CURRENT;
    }

    persistent |= update_persistence(&state->thermal_count,
        (immediate & EVPS_INTEGRITY_THERMAL_RESIDUAL) != 0u,
        EVPS_INTEGRITY_THERMAL_RESIDUAL);
    persistent |= update_persistence(&state->voltage_count,
        (immediate & EVPS_INTEGRITY_VOLTAGE_MODEL) != 0u,
        EVPS_INTEGRITY_VOLTAGE_MODEL);
    persistent |= update_persistence(&state->terminal_power_count,
        (immediate & EVPS_INTEGRITY_TERMINAL_POWER) != 0u,
        EVPS_INTEGRITY_TERMINAL_POWER);
    persistent |= update_persistence(&state->power_conversion_count,
        (immediate & EVPS_INTEGRITY_POWER_CONVERSION) != 0u,
        EVPS_INTEGRITY_POWER_CONVERSION);
    persistent |= update_persistence(&state->soc_count,
        (immediate & EVPS_INTEGRITY_SOC_CURRENT) != 0u,
        EVPS_INTEGRITY_SOC_CURRENT);

    report->immediate_flags = immediate;
    report->persistent_flags = persistent;
    report->observer_valid =
        ((immediate & EVPS_INTEGRITY_OBSERVER_INVALID) == 0u) ? 1u : 0u;
    report->sample_sequence = sequence;
    return 0;
}
