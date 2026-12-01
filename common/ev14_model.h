#ifndef EV14_MODEL_H
#define EV14_MODEL_H

#include <stdint.h>

/*
 * EV14: 14-degree-of-freedom full-car model.
 *
 * Mechanical generalized coordinates:
 *   1-6   sprung-body X, Y, Z, roll, pitch, yaw
 *   7-10  FL, FR, RL, RR unsprung vertical displacement
 *   11-14 FL, FR, RL, RR wheel rotation
 *
 * The integrated state stores q and q_dot (28 scalar states).  Steering is an
 * externally supplied road-wheel angle; it is not an additional mechanical DOF.
 * All coordinates are perturbations about the nominal static ride condition.
 *
 * This is a transparent, research-grade baseline model. It is not a calibrated
 * multibody model, a tire-certified model, or a safety-qualified control plant.
 */

#ifdef __cplusplus
extern "C" {
#endif

#define EV14_WHEEL_COUNT 4
#define EV14_PI 3.14159265358979323846
#define EV14_DEG_TO_RAD (EV14_PI / 180.0)

#define EV14_W_FL 0
#define EV14_W_FR 1
#define EV14_W_RL 2
#define EV14_W_RR 3

#define EV14_FLAG_NONE             0u
#define EV14_FLAG_INVALID_INPUT    (1u << 0)
#define EV14_FLAG_KINEMATIC_LIMIT  (1u << 1)
#define EV14_FLAG_DYNAMIC_LIMIT    (1u << 2)
#define EV14_FLAG_CONTINUITY       (1u << 3)

#define EV14_VERDICT_ACCEPT 0u
#define EV14_VERDICT_LIMIT  1u
#define EV14_VERDICT_REJECT 2u

typedef struct {
    /* Vehicle mass and sprung-body inertias. */
    double mass_total_kg;
    double mass_sprung_kg;
    double mass_unsprung_kg[EV14_WHEEL_COUNT];
    double gravity_mps2;
    double wheel_inertia_kgm2[EV14_WHEEL_COUNT];
    double Ixx_kgm2;
    double Iyy_kgm2;
    double Izz_kgm2;

    /* Wheel-centre locations in sprung-CG body coordinates. x forward, y left. */
    double wheel_x_m[EV14_WHEEL_COUNT];
    double wheel_y_m[EV14_WHEEL_COUNT];
    double cg_height_m;
    double static_normal_load_N[EV14_WHEEL_COUNT];

    /* Suspension wheel-equivalent rates; positive compression is wheel-up/body-down. */
    double spring_rate_Npm[EV14_WHEEL_COUNT];
    double damper_Nspm[EV14_WHEEL_COUNT];
    double antiroll_front_Nmrad;
    double antiroll_rear_Nmrad;
    double bump_engage_m[EV14_WHEEL_COUNT];
    double rebound_engage_m[EV14_WHEEL_COUNT];
    double bump_rate_Npm[EV14_WHEEL_COUNT];
    double rebound_rate_Npm[EV14_WHEEL_COUNT];
    double suspension_friction_N[EV14_WHEEL_COUNT];

    /* Tire model. */
    double tire_radius_m;
    double tire_vertical_rate_Npm;
    double tire_vertical_damping_Nspm;
    double longitudinal_slip_stiffness_N;
    double lateral_cornering_stiffness_Nprad;
    double camber_thrust_Nprad;
    double static_camber_rad[EV14_WHEEL_COUNT];
    double friction_default;

    /* Steering and dual-motor AWD. */
    double wheelbase_m;
    double steering_limit_rad;
    double front_gear_ratio;
    double rear_gear_ratio;
    double front_gear_efficiency;
    double rear_gear_efficiency;
    double front_motor_torque_max_Nm;
    double rear_motor_torque_max_Nm;
    double front_motor_regen_max_Nm;
    double rear_motor_regen_max_Nm;
    double front_motor_power_max_W;
    double rear_motor_power_max_W;
    double front_motor_speed_max_radps;
    double rear_motor_speed_max_radps;
    double front_brake_torque_max_Nm;
    double rear_brake_torque_max_Nm;

    /* Road-load and numerical parameters. */
    double drag_coefficient;
    double frontal_area_m2;
    double air_density_kgpm3;
    double aero_centre_height_m;
    double rolling_resistance_coefficient;
    double integration_step_s;
    double low_speed_regularization_mps;
} ev14_params_t;

typedef struct {
    /* Six sprung-body generalized coordinates. */
    double x_m, y_m, z_m;
    double roll_rad, pitch_rad, yaw_rad;
    /* Body translational velocity in body axes and body angular rates. */
    double u_mps, v_mps, w_mps;
    double p_radps, q_radps, r_radps;
    /* Four unsprung vertical coordinates and rates. */
    double wheel_z_m[EV14_WHEEL_COUNT];
    double wheel_vz_mps[EV14_WHEEL_COUNT];
    /* Four wheel rotation coordinates and angular speeds. */
    double wheel_angle_rad[EV14_WHEEL_COUNT];
    double wheel_omega_radps[EV14_WHEEL_COUNT];
} ev14_state_t;

typedef struct {
    /* Inputs are actual actuator quantities, not requests upstream of actuator dynamics. */
    double steering_angle_rad;              /* common front road-wheel angle */
    double front_motor_torque_Nm;            /* signed motor-shaft torque */
    double rear_motor_torque_Nm;             /* signed motor-shaft torque */
    double brake_torque_Nm[EV14_WHEEL_COUNT];/* non-negative friction-brake magnitude */
    double road_height_m[EV14_WHEEL_COUNT];  /* local road elevation perturbation */
    double road_friction[EV14_WHEEL_COUNT]; /* local mu; <=0 selects default */
    double road_grade_rad;
    double road_bank_rad;
} ev14_input_t;

typedef struct {
    double tire_fx_wheel_N[EV14_WHEEL_COUNT];
    double tire_fy_wheel_N[EV14_WHEEL_COUNT];
    double tire_fx_body_N[EV14_WHEEL_COUNT];
    double tire_fy_body_N[EV14_WHEEL_COUNT];
    double tire_normal_load_N[EV14_WHEEL_COUNT];
    double longitudinal_slip[EV14_WHEEL_COUNT];
    double lateral_slip_angle_rad[EV14_WHEEL_COUNT];
    double suspension_force_body_N[EV14_WHEEL_COUNT];
    double suspension_travel_m[EV14_WHEEL_COUNT];
    double wheel_drive_torque_Nm[EV14_WHEEL_COUNT];
    double wheel_brake_torque_signed_Nm[EV14_WHEEL_COUNT];
    double ax_body_mps2, ay_body_mps2, az_body_mps2;
    double roll_accel_radps2, pitch_accel_radps2, yaw_accel_radps2;
    double friction_utilization[EV14_WHEEL_COUNT];
} ev14_output_t;

typedef struct {
    double timestamp_s;
    double x_m;
    double y_m;
    double speed_mps;
    double longitudinal_accel_mps2;
    double curvature_inv_m;
    double road_friction;
} ev14_trajectory_point_t;

typedef struct {
    double max_road_wheel_angle_rad;
    double friction_utilization_limit;
    double max_longitudinal_accel_mps2;
    double max_braking_decel_mps2;
    double max_curvature_rate_inv_mps;
    double max_accel_jerk_mps3;
    double max_sample_gap_s;
} ev14_motion_limits_t;

typedef struct {
    uint32_t flags;
    uint32_t verdict;
    double required_steering_angle_rad;
    double lateral_accel_mps2;
    double total_accel_mps2;
    double friction_limit_mps2;
} ev14_motion_assessment_t;

/* Initialises the nominal sedan parameter set documented in parameters/. */
void ev14_params_default(ev14_params_t *params);
void ev14_state_zero(ev14_state_t *state, double initial_speed_mps, const ev14_params_t *params);
void ev14_input_default(ev14_input_t *input, const ev14_params_t *params);
int ev14_params_validate(const ev14_params_t *params);
int ev14_state_validate(const ev14_state_t *state);

/* Evaluate derivatives and physical outputs at the supplied state/input. */
int ev14_evaluate(const ev14_params_t *params,
                  const ev14_state_t *state,
                  const ev14_input_t *input,
                  ev14_state_t *derivative,
                  ev14_output_t *output);

/* One fixed-step classical fourth-order Runge-Kutta integration step. */
int ev14_step_rk4(const ev14_params_t *params,
                  ev14_state_t *state,
                  const ev14_input_t *input,
                  double dt_s,
                  ev14_output_t *output);

/* Basic trajectory feasibility gate: kinematic, friction and continuity checks. */
void ev14_motion_limits_default(ev14_motion_limits_t *limits, const ev14_params_t *params);
int ev14_motion_assess(const ev14_params_t *params,
                       const ev14_motion_limits_t *limits,
                       const ev14_trajectory_point_t *current,
                       const ev14_trajectory_point_t *previous,
                       ev14_motion_assessment_t *assessment);

#ifdef __cplusplus
}
#endif

#endif /* EV14_MODEL_H */
