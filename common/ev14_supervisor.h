#ifndef EV14_SUPERVISOR_H
#define EV14_SUPERVISOR_H

#include <stdint.h>
#include "ev14_powertrain.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    EV14_INT_THERMAL = 1u << 0,
    EV14_INT_VOLTAGE = 1u << 1,
    EV14_INT_TERMINAL_POWER = 1u << 2,
    EV14_INT_POWER_CONVERSION = 1u << 3,
    EV14_INT_SOC_CURRENT = 1u << 4,
    EV14_INT_SEQUENCE_GAP = 1u << 5,
    EV14_INT_INVALID_SAMPLE = 1u << 6,
    EV14_INT_OBSERVER_INVALID = 1u << 7
};

typedef enum {
    EV14_MODE_NORMAL = 0,
    EV14_MODE_DEGRADED = 1,
    EV14_MODE_SAFE = 2
} ev14_supervisor_mode_t;

typedef struct {
    uint32_t initialized;
    uint32_t previous_sequence;
    double observer_temperature_c;
    double previous_soc_0_1;
    uint32_t thermal_count;
    uint32_t voltage_count;
    uint32_t terminal_power_count;
    uint32_t conversion_count;
    uint32_t soc_count;
} ev14_supervisor_state_t;

/* Controller-visible sample only. Plant thermal truth is deliberately absent. */
typedef struct {
    uint32_t sequence;
    double dt_s;
    double battery_soc_0_1;
    double battery_voltage_v;
    double battery_current_a;
    double battery_terminal_power_w;
    double battery_temperature_reported_c;
    double front_motor_mechanical_power_w;
    double rear_motor_mechanical_power_w;
} ev14_supervisor_sample_t;

typedef struct {
    double estimated_temperature_c;
    double thermal_residual_c;
    double voltage_residual_v;
    double terminal_power_residual_w;
    double conversion_residual_w;
    double soc_current_residual_0_1;
    uint32_t immediate_flags;
    uint32_t persistent_flags;
    uint32_t observer_valid;
    uint32_t sequence;
} ev14_supervisor_report_t;

void ev14_supervisor_init(ev14_supervisor_state_t *state,
                          const ev14_powertrain_params_t *params);
int ev14_supervisor_update(ev14_supervisor_state_t *state,
                           const ev14_powertrain_params_t *params,
                           const ev14_supervisor_sample_t *sample,
                           ev14_supervisor_report_t *report);
const char *ev14_supervisor_mode_name(ev14_supervisor_mode_t mode);

ev14_supervisor_mode_t ev14_supervisor_arbitrate(
    const ev14_supervisor_report_t *integrity,
    const ev14_motion_assessment_t *motion,
    double reported_battery_temperature_c,
    double soc_0_1,
    const ev14_powertrain_params_t *powertrain_params);

#ifdef __cplusplus
}
#endif
#endif
