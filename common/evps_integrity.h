#ifndef EVPS_INTEGRITY_H
#define EVPS_INTEGRITY_H

/*
 * EVPS v0.4 supervisor-side cross-domain integrity monitor.
 *
 * The observer deliberately uses a separate, approximate parameter set from
 * the plant. It consumes only controller-visible measurements; no plant
 * ground-truth value is accepted by this interface.
 */
#include <stdint.h>
#include "evps_messages.h"

#define EVPS_OBSERVER_INITIAL_TEMP_C             25.0f
#define EVPS_OBSERVER_R0_AT_25C_OHM               0.05775f
#define EVPS_OBSERVER_R_TEMP_COEFF_PER_C           0.0065f
#define EVPS_OBSERVER_THERMAL_CAPACITY_J_PER_K 385000.0f
#define EVPS_OBSERVER_COOLING_W_PER_K              72.0f
#define EVPS_OBSERVER_AMBIENT_TEMP_C               25.0f

/* Residual thresholds are initial engineering thresholds, not calibrated limits. */
#define EVPS_RESIDUAL_THERMAL_LIMIT_C               1.0f
#define EVPS_RESIDUAL_VOLTAGE_LIMIT_V               1.5f
#define EVPS_RESIDUAL_TERMINAL_POWER_LIMIT_W      100.0f
#define EVPS_RESIDUAL_POWER_CONVERSION_LIMIT_W    750.0f
#define EVPS_RESIDUAL_SOC_LIMIT                     0.000005f
#define EVPS_RESIDUAL_PERSISTENCE_SAMPLES             3u

#define EVPS_INTEGRITY_THERMAL_RESIDUAL       (1u << 0)
#define EVPS_INTEGRITY_VOLTAGE_MODEL          (1u << 1)
#define EVPS_INTEGRITY_TERMINAL_POWER         (1u << 2)
#define EVPS_INTEGRITY_POWER_CONVERSION       (1u << 3)
#define EVPS_INTEGRITY_SOC_CURRENT            (1u << 4)
#define EVPS_INTEGRITY_SEQUENCE_GAP           (1u << 5)
#define EVPS_INTEGRITY_INVALID_SAMPLE         (1u << 6)
#define EVPS_INTEGRITY_OBSERVER_INVALID       (1u << 7)

/* Stateful observer state belongs only to the vehicle-supervisor process. */
typedef struct {
    uint32_t initialized;
    uint32_t previous_sequence;
    float estimated_battery_temperature_c;
    float previous_soc_0_1;
    uint32_t thermal_count;
    uint32_t voltage_count;
    uint32_t terminal_power_count;
    uint32_t power_conversion_count;
    uint32_t soc_count;
} evps_integrity_state_t;

void evps_integrity_init(evps_integrity_state_t *state);

/*
 * Update the observer and residual bank from one sensor-visible sample.
 * Returns 0 on success, -1 for invalid input. A successful call fills report.
 */
int evps_integrity_update(evps_integrity_state_t *state,
                          const evps_measurement_t *measurement,
                          uint32_t sequence,
                          evps_integrity_report_t *report);

#endif /* EVPS_INTEGRITY_H */
