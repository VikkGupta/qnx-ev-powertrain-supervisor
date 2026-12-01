#ifndef VEHICLE_MOTION_SYSTEM_H
#define VEHICLE_MOTION_SYSTEM_H

#include <stdint.h>
#include "ev14_model.h"
#include "ev14_powertrain.h"
#include "ev14_supervisor.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double steering_angle_rad;
    double steering_target_angle_rad;
    double accelerator_0_1;
    double brake_0_1;
    double road_friction;
    double road_grade_rad;
    double road_bank_rad;
    double road_height_m[EV14_WHEEL_COUNT];
} vehicle_motion_input_t;

typedef struct {
    ev14_params_t vehicle_params;
    ev14_powertrain_params_t powertrain_params;
    ev14_motion_limits_t motion_limits;
    ev14_state_t vehicle_state;
    ev14_powertrain_state_t powertrain_state;
    ev14_supervisor_state_t supervisor_state;
    ev14_trajectory_point_t previous_trajectory_point;
    ev14_output_t vehicle_output;
    double time_s;
    double previous_ax_mps2;
    double steering_target_angle_rad;
    double steering_actual_angle_rad;
    double steering_actuator_tau_s;
    double steering_rate_limit_radps;
    uint32_t sequence;
    uint32_t has_previous_trajectory;
    ev14_supervisor_mode_t mode;
} vehicle_motion_system_t;

typedef struct {
    double time_s;
    uint32_t sequence;
    ev14_state_t state;
    ev14_output_t vehicle;
    ev14_powertrain_output_t powertrain;
    ev14_supervisor_report_t integrity;
    ev14_motion_assessment_t motion;
    ev14_supervisor_mode_t mode;
    double steering_angle_rad;
    double steering_target_angle_rad;
    double accelerator_0_1;
    double brake_0_1;
    double road_friction;
    double battery_temperature_reported_c;
} vehicle_motion_telemetry_t;

void vehicle_motion_input_default(vehicle_motion_input_t *input,
                                  const ev14_params_t *vehicle_params);
int vehicle_motion_system_init(vehicle_motion_system_t *system,
                               double initial_speed_mps);
int vehicle_motion_system_step(vehicle_motion_system_t *system,
                               const vehicle_motion_input_t *input,
                               double control_dt_s,
                               vehicle_motion_telemetry_t *telemetry);

/* Stable versioned CSV telemetry contract; first row contains column names. */
void vehicle_motion_telemetry_write_header(void *file_handle);
int vehicle_motion_telemetry_write_row(void *file_handle,
                                       const vehicle_motion_telemetry_t *telemetry);

#ifdef __cplusplus
}
#endif
#endif
