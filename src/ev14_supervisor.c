#include "ev14_supervisor.h"

#include <math.h>
#include <string.h>

#define EV14_SUP_PERSISTENCE 3u
#define EV14_SUP_THERMAL_LIMIT_C 1.0
#define EV14_SUP_VOLTAGE_LIMIT_V 5.0
#define EV14_SUP_POWER_LIMIT_W 250.0
#define EV14_SUP_CONVERSION_LIMIT_W 2500.0
#define EV14_SUP_SOC_LIMIT 0.000005

/* Deliberately independent observer calibration, offset from the plant. */
#define EV14_OBSERVER_R0_SCALE 1.05
#define EV14_OBSERVER_TEMP_COEFF_SCALE 0.97
#define EV14_OBSERVER_THERMAL_CAPACITY_SCALE 1.0333333333333333
#define EV14_OBSERVER_COOLING_SCALE 0.95

static uint32_t update_counter(uint32_t count, int exceeded)
{
    if (exceeded) return (count < EV14_SUP_PERSISTENCE) ? count + 1u : count;
    return 0u;
}

static uint32_t persistent_if(uint32_t count, uint32_t flag)
{
    return (count >= EV14_SUP_PERSISTENCE) ? flag : 0u;
}

void ev14_supervisor_init(ev14_supervisor_state_t *s,
                          const ev14_powertrain_params_t *p)
{
    if (s == NULL) return;
    memset(s, 0, sizeof(*s));
    if (p != NULL) s->observer_temperature_c = p->initial_temperature_c;
}

int ev14_supervisor_update(ev14_supervisor_state_t *s,
                           const ev14_powertrain_params_t *p,
                           const ev14_supervisor_sample_t *m,
                           ev14_supervisor_report_t *r)
{
    double robs, cap, ua, heat, expected_voltage, expected_power;
    double soc_delta_expected;
    uint32_t flags = 0u;
    int was_initialized;
    if (s == NULL || p == NULL || m == NULL || r == NULL ||
        !ev14_powertrain_params_validate(p) ||
        !isfinite(s->observer_temperature_c) ||
        !isfinite(s->previous_soc_0_1) ||
        !isfinite(m->dt_s) || m->dt_s <= 0.0 || m->dt_s > 0.1 ||
        !isfinite(m->battery_soc_0_1) || m->battery_soc_0_1 < p->min_soc_0_1 || m->battery_soc_0_1 > p->max_soc_0_1 ||
        !isfinite(m->battery_voltage_v) || m->battery_voltage_v <= 0.0 || m->battery_voltage_v > 1500.0 ||
        !isfinite(m->battery_current_a) || fabs(m->battery_current_a) > 5000.0 ||
        !isfinite(m->battery_terminal_power_w) || fabs(m->battery_terminal_power_w) > 1.0e7 ||
        !isfinite(m->battery_temperature_reported_c) || m->battery_temperature_reported_c < -80.0 || m->battery_temperature_reported_c > 150.0 ||
        !isfinite(m->front_motor_mechanical_power_w) || fabs(m->front_motor_mechanical_power_w) > 1.0e7 ||
        !isfinite(m->rear_motor_mechanical_power_w) || fabs(m->rear_motor_mechanical_power_w) > 1.0e7) return -1;
    memset(r, 0, sizeof(*r));
    r->sequence = m->sequence;
    was_initialized = (s->initialized != 0u);
    if (!s->initialized) {
        s->initialized = 1u;
        s->previous_sequence = m->sequence;
        s->previous_soc_0_1 = m->battery_soc_0_1;
    } else if (m->sequence != s->previous_sequence + 1u) {
        flags |= EV14_INT_SEQUENCE_GAP;
    }

    robs = (p->resistance_25c_ohm * EV14_OBSERVER_R0_SCALE) *
           (1.0 + p->resistance_temp_coeff_per_k * EV14_OBSERVER_TEMP_COEFF_SCALE *
            (s->observer_temperature_c - 25.0));
    cap = p->thermal_capacity_j_per_k * EV14_OBSERVER_THERMAL_CAPACITY_SCALE;
    ua = p->cooling_ua_w_per_k * EV14_OBSERVER_COOLING_SCALE;
    heat = m->battery_current_a * m->battery_current_a * robs;
    s->observer_temperature_c += (heat - ua *
        (s->observer_temperature_c - p->ambient_temperature_c)) * m->dt_s / cap;

    r->thermal_residual_c = m->battery_temperature_reported_c - s->observer_temperature_c;
    expected_voltage = ev14_powertrain_ocv_from_soc(p, m->battery_soc_0_1) -
                       m->battery_current_a * robs;
    r->voltage_residual_v = m->battery_voltage_v - expected_voltage;
    r->terminal_power_residual_w = m->battery_terminal_power_w -
                                   (m->battery_voltage_v * m->battery_current_a);
    expected_power = m->front_motor_mechanical_power_w / p->front_motor_efficiency +
                     m->rear_motor_mechanical_power_w / p->rear_motor_efficiency +
                     p->auxiliary_power_w;
    /* Negative shaft power uses the separate regenerative efficiency. */
    if (m->front_motor_mechanical_power_w < 0.0) {
        expected_power = expected_power - m->front_motor_mechanical_power_w / p->front_motor_efficiency +
                         m->front_motor_mechanical_power_w * p->front_regen_efficiency;
    }
    if (m->rear_motor_mechanical_power_w < 0.0) {
        expected_power = expected_power - m->rear_motor_mechanical_power_w / p->rear_motor_efficiency +
                         m->rear_motor_mechanical_power_w * p->rear_regen_efficiency;
    }
    r->conversion_residual_w = m->battery_terminal_power_w - expected_power;

    if (was_initialized) {
        soc_delta_expected = -m->battery_current_a * m->dt_s / (p->capacity_ah * 3600.0);
        r->soc_current_residual_0_1 =
            (m->battery_soc_0_1 - s->previous_soc_0_1) - soc_delta_expected;
    }

    if (fabs(r->thermal_residual_c) > EV14_SUP_THERMAL_LIMIT_C) flags |= EV14_INT_THERMAL;
    if (fabs(r->voltage_residual_v) > EV14_SUP_VOLTAGE_LIMIT_V) flags |= EV14_INT_VOLTAGE;
    if (fabs(r->terminal_power_residual_w) > EV14_SUP_POWER_LIMIT_W) flags |= EV14_INT_TERMINAL_POWER;
    if (fabs(r->conversion_residual_w) > EV14_SUP_CONVERSION_LIMIT_W) flags |= EV14_INT_POWER_CONVERSION;
    if (fabs(r->soc_current_residual_0_1) > EV14_SUP_SOC_LIMIT) flags |= EV14_INT_SOC_CURRENT;
    r->immediate_flags = flags;

    s->thermal_count = update_counter(s->thermal_count, (flags & EV14_INT_THERMAL) != 0u);
    s->voltage_count = update_counter(s->voltage_count, (flags & EV14_INT_VOLTAGE) != 0u);
    s->terminal_power_count = update_counter(s->terminal_power_count, (flags & EV14_INT_TERMINAL_POWER) != 0u);
    s->conversion_count = update_counter(s->conversion_count, (flags & EV14_INT_POWER_CONVERSION) != 0u);
    s->soc_count = update_counter(s->soc_count, (flags & EV14_INT_SOC_CURRENT) != 0u);
    r->persistent_flags =
        persistent_if(s->thermal_count, EV14_INT_THERMAL) |
        persistent_if(s->voltage_count, EV14_INT_VOLTAGE) |
        persistent_if(s->terminal_power_count, EV14_INT_TERMINAL_POWER) |
        persistent_if(s->conversion_count, EV14_INT_POWER_CONVERSION) |
        persistent_if(s->soc_count, EV14_INT_SOC_CURRENT);
    r->observer_valid = (isfinite(s->observer_temperature_c) && isfinite(robs) && robs > 0.0) ? 1u : 0u;
    if (!r->observer_valid) {
        r->immediate_flags |= EV14_INT_OBSERVER_INVALID;
        r->persistent_flags |= EV14_INT_OBSERVER_INVALID;
    }
    r->estimated_temperature_c = s->observer_temperature_c;
    s->previous_sequence = m->sequence;
    s->previous_soc_0_1 = m->battery_soc_0_1;
    return 0;
}

const char *ev14_supervisor_mode_name(ev14_supervisor_mode_t mode)
{
    switch (mode) {
    case EV14_MODE_NORMAL: return "NORMAL";
    case EV14_MODE_DEGRADED: return "DEGRADED";
    case EV14_MODE_SAFE: return "SAFE";
    default: return "UNKNOWN";
    }
}

ev14_supervisor_mode_t ev14_supervisor_arbitrate(
    const ev14_supervisor_report_t *integrity,
    const ev14_motion_assessment_t *motion,
    double temp_c, double soc, const ev14_powertrain_params_t *p)
{
    if (integrity == NULL || motion == NULL || p == NULL ||
        !ev14_powertrain_params_validate(p) || !isfinite(temp_c) || !isfinite(soc) ||
        !isfinite(integrity->estimated_temperature_c) ||
        !isfinite(motion->lateral_accel_mps2) || !isfinite(motion->total_accel_mps2)) return EV14_MODE_SAFE;
    if ((integrity->immediate_flags & (EV14_INT_INVALID_SAMPLE | EV14_INT_OBSERVER_INVALID)) != 0u ||
        (integrity->persistent_flags & (EV14_INT_THERMAL | EV14_INT_VOLTAGE |
         EV14_INT_TERMINAL_POWER | EV14_INT_POWER_CONVERSION | EV14_INT_SOC_CURRENT |
         EV14_INT_OBSERVER_INVALID)) != 0u || temp_c >= p->thermal_safe_c ||
        soc < p->min_soc_0_1 || soc > p->max_soc_0_1 ||
        motion->verdict == EV14_VERDICT_REJECT) return EV14_MODE_SAFE;
    if (integrity->immediate_flags != 0u || motion->verdict == EV14_VERDICT_LIMIT) {
        return EV14_MODE_DEGRADED;
    }
    return EV14_MODE_NORMAL;
}
