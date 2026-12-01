#include "vehicle_motion_system.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MOTION_CONTROL_DT_S 0.010
#define MOTION_LOG_SCHEMA_VERSION 1

static double clampd(double x, double lo, double hi)
{
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static double average2(double a, double b) { return 0.5 * (a + b); }

void vehicle_motion_input_default(vehicle_motion_input_t *in,
                                  const ev14_params_t *p)
{
    if (in == NULL) return;
    memset(in, 0, sizeof(*in));
    in->road_friction = (p != NULL) ? p->friction_default : 0.95;
}

int vehicle_motion_system_init(vehicle_motion_system_t *sys, double initial_speed_mps)
{
    if (sys == NULL || !isfinite(initial_speed_mps) || initial_speed_mps < 0.0 || initial_speed_mps > 150.0) return -1;
    memset(sys, 0, sizeof(*sys));
    ev14_params_default(&sys->vehicle_params);
    ev14_powertrain_params_default(&sys->powertrain_params);
    ev14_motion_limits_default(&sys->motion_limits, &sys->vehicle_params);
    if (!ev14_params_validate(&sys->vehicle_params) ||
        !ev14_powertrain_params_validate(&sys->powertrain_params)) return -2;
    ev14_state_zero(&sys->vehicle_state, initial_speed_mps, &sys->vehicle_params);
    ev14_powertrain_state_init(&sys->powertrain_state, &sys->powertrain_params);
    ev14_supervisor_init(&sys->supervisor_state, &sys->powertrain_params);
    sys->mode = EV14_MODE_NORMAL;
    sys->steering_actuator_tau_s = 0.08; /* tau_steer from the vehicle register */
    sys->steering_rate_limit_radps = 0.60; /* delta_dot_max from the vehicle register */
    sys->sequence = 0u;
    sys->time_s = 0.0;
    {
        ev14_input_t initial;
        ev14_state_t derivative;
        ev14_input_default(&initial, &sys->vehicle_params);
        if (ev14_evaluate(&sys->vehicle_params, &sys->vehicle_state, &initial,
                          &derivative, &sys->vehicle_output) != 0) return -3;
    }
    return 0;
}

static void build_supervisor_sample(const vehicle_motion_system_t *sys,
                                    const ev14_powertrain_output_t *pt,
                                    double sensor_temp,
                                    ev14_supervisor_sample_t *sample,
                                    uint32_t sequence,
                                    double dt)
{
    memset(sample, 0, sizeof(*sample));
    sample->sequence = sequence;
    sample->dt_s = dt;
    sample->battery_soc_0_1 = pt->battery_soc_0_1;
    sample->battery_voltage_v = pt->battery_voltage_v;
    sample->battery_current_a = pt->battery_current_a;
    sample->battery_terminal_power_w = pt->battery_terminal_power_w;
    sample->battery_temperature_reported_c = sensor_temp;
    sample->front_motor_mechanical_power_w = pt->front_motor_mechanical_power_w;
    sample->rear_motor_mechanical_power_w = pt->rear_motor_mechanical_power_w;
    (void)sys;
}

static int vehicle_motion_system_step_inplace(vehicle_motion_system_t *sys,
                                               const vehicle_motion_input_t *in,
                                               double control_dt,
                                               vehicle_motion_telemetry_t *t)
{
    ev14_trajectory_point_t current_point;
    ev14_motion_assessment_t motion;
    ev14_powertrain_output_t pt;
    ev14_supervisor_sample_t supervisor_sample;
    ev14_input_t plant_input;
    ev14_supervisor_report_t integrity;
    ev14_supervisor_mode_t mode;
    double speed, curvature, accel_cmd, front_speed, rear_speed;
    double sensor_temp;
    unsigned int substeps, i;
    int rc;

    if (sys == NULL || in == NULL || t == NULL ||
        !ev14_params_validate(&sys->vehicle_params) ||
        !ev14_powertrain_params_validate(&sys->powertrain_params) ||
        !ev14_state_validate(&sys->vehicle_state) ||
        !isfinite(sys->powertrain_state.soc_0_1) ||
        sys->powertrain_state.soc_0_1 < sys->powertrain_params.min_soc_0_1 ||
        sys->powertrain_state.soc_0_1 > sys->powertrain_params.max_soc_0_1 ||
        !isfinite(sys->powertrain_state.battery_temperature_c) ||
        !isfinite(sys->supervisor_state.observer_temperature_c) ||
        !isfinite(sys->supervisor_state.previous_soc_0_1) ||
        !isfinite(sys->steering_actual_angle_rad) || !isfinite(sys->steering_target_angle_rad) ||
        !isfinite(sys->steering_actuator_tau_s) || sys->steering_actuator_tau_s <= 0.0 ||
        !isfinite(sys->steering_rate_limit_radps) || sys->steering_rate_limit_radps <= 0.0 ||
        sys->mode < EV14_MODE_NORMAL || sys->mode > EV14_MODE_SAFE ||
        !isfinite(sys->time_s) || sys->time_s < 0.0 || sys->sequence == UINT32_MAX ||
        !isfinite(control_dt) || control_dt <= 0.0 || control_dt > 0.05 ||
        !isfinite(in->steering_angle_rad) ||
        fabs(in->steering_angle_rad) > sys->vehicle_params.steering_limit_rad ||
        !isfinite(in->steering_target_angle_rad) ||
        fabs(in->steering_target_angle_rad) > sys->vehicle_params.steering_limit_rad ||
        !isfinite(in->accelerator_0_1) || !isfinite(in->brake_0_1) ||
        !isfinite(in->road_friction) || !isfinite(in->road_grade_rad) ||
        !isfinite(in->road_bank_rad) ||
        in->accelerator_0_1 < 0.0 || in->accelerator_0_1 > 1.0 ||
        in->brake_0_1 < 0.0 || in->brake_0_1 > 1.0 ||
        in->road_friction < 0.05 || in->road_friction > 1.5 ||
        fabs(in->road_grade_rad) > 0.14888994760949725 ||
        fabs(in->road_bank_rad) > 0.13962634015954636) return -1;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        if (!isfinite(in->road_height_m[i]) || fabs(in->road_height_m[i]) > 0.50) return -1;
    }

    substeps = (unsigned int)(control_dt / sys->vehicle_params.integration_step_s + 0.5);
    if (substeps == 0u || fabs((double)substeps * sys->vehicle_params.integration_step_s - control_dt) > 1.0e-8) return -2;

    speed = hypot(sys->vehicle_state.u_mps, sys->vehicle_state.v_mps);
    curvature = tan(in->steering_angle_rad) / sys->vehicle_params.wheelbase_m;
    memset(&current_point, 0, sizeof(current_point));
    current_point.timestamp_s = sys->time_s + control_dt;
    current_point.x_m = sys->vehicle_state.x_m;
    current_point.y_m = sys->vehicle_state.y_m;
    current_point.speed_mps = speed;
    /* Assess commanded trajectory demand, not measured plant acceleration derivative. */
    current_point.longitudinal_accel_mps2 = (in->accelerator_0_1 * 3.5) - (in->brake_0_1 * 6.0);
    current_point.curvature_inv_m = curvature;
    current_point.road_friction = in->road_friction;
    rc = ev14_motion_assess(&sys->vehicle_params, &sys->motion_limits,
                            &current_point,
                            sys->has_previous_trajectory ? &sys->previous_trajectory_point : NULL,
                            &motion);
    if (rc != 0) return -3;

    accel_cmd = in->accelerator_0_1;
    if (motion.verdict == EV14_VERDICT_LIMIT) accel_cmd *= 0.75;
    if (motion.verdict == EV14_VERDICT_REJECT) accel_cmd = 0.0;

    front_speed = average2(sys->vehicle_state.wheel_omega_radps[EV14_W_FL],
                           sys->vehicle_state.wheel_omega_radps[EV14_W_FR]) *
                  sys->powertrain_params.front_gear_ratio;
    rear_speed = average2(sys->vehicle_state.wheel_omega_radps[EV14_W_RL],
                          sys->vehicle_state.wheel_omega_radps[EV14_W_RR]) *
                 sys->powertrain_params.rear_gear_ratio;
    rc = ev14_powertrain_step(&sys->powertrain_params, &sys->powertrain_state,
                              control_dt, accel_cmd, in->brake_0_1,
                              front_speed, rear_speed, &pt);
    if (rc != 0) return -4;

    ev14_input_default(&plant_input, &sys->vehicle_params);
    sys->steering_target_angle_rad = clampd(in->steering_angle_rad,
        -sys->vehicle_params.steering_limit_rad, sys->vehicle_params.steering_limit_rad);
    {
        double alpha = control_dt / (sys->steering_actuator_tau_s + control_dt);
        double step = alpha * (sys->steering_target_angle_rad - sys->steering_actual_angle_rad);
        double max_step = sys->steering_rate_limit_radps * control_dt;
        step = clampd(step, -max_step, max_step);
        sys->steering_actual_angle_rad += step;
    }
    plant_input.steering_angle_rad = sys->steering_actual_angle_rad;
    plant_input.front_motor_torque_Nm = pt.applied_front_motor_torque_nm;
    plant_input.rear_motor_torque_Nm = pt.applied_rear_motor_torque_nm;
    plant_input.road_grade_rad = in->road_grade_rad;
    plant_input.road_bank_rad = in->road_bank_rad;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        plant_input.road_height_m[i] = in->road_height_m[i];
        plant_input.road_friction[i] = in->road_friction;
        plant_input.brake_torque_Nm[i] = pt.front_friction_brake_torque_nm[i];
    }
    for (i = 0; i < substeps; ++i) {
        rc = ev14_step_rk4(&sys->vehicle_params, &sys->vehicle_state,
                           &plant_input, sys->vehicle_params.integration_step_s,
                           &sys->vehicle_output);
        if (rc != 0) return -5;
    }
    sys->time_s += control_dt;
    sys->sequence += 1u;
    sys->previous_ax_mps2 = sys->vehicle_output.ax_body_mps2;
    sys->previous_trajectory_point = current_point;
    sys->has_previous_trajectory = 1u;

    /* Synthetic sensor channel has small deterministic noise; plant truth is not fed to the observer. */
    sensor_temp = sys->powertrain_state.battery_temperature_c +
                  0.025 * sin((double)sys->sequence * 0.37);
    build_supervisor_sample(sys, &pt, sensor_temp, &supervisor_sample,
                            sys->sequence, control_dt);
    rc = ev14_supervisor_update(&sys->supervisor_state, &sys->powertrain_params,
                                &supervisor_sample, &integrity);
    if (rc != 0) return -6;
    mode = ev14_supervisor_arbitrate(&integrity, &motion, sensor_temp,
                                     sys->powertrain_state.soc_0_1,
                                     &sys->powertrain_params);
    sys->mode = mode;

    memset(t, 0, sizeof(*t));
    t->time_s = sys->time_s;
    t->sequence = sys->sequence;
    t->state = sys->vehicle_state;
    t->vehicle = sys->vehicle_output;
    t->powertrain = pt;
    t->integrity = integrity;
    t->motion = motion;
    t->mode = mode;
    t->steering_angle_rad = plant_input.steering_angle_rad;
    t->steering_target_angle_rad = sys->steering_target_angle_rad;
    t->accelerator_0_1 = in->accelerator_0_1;
    t->brake_0_1 = in->brake_0_1;
    t->road_friction = in->road_friction;
    t->battery_temperature_reported_c = sensor_temp;
    return 0;
}

int vehicle_motion_system_step(vehicle_motion_system_t *sys,
                               const vehicle_motion_input_t *in,
                               double control_dt,
                               vehicle_motion_telemetry_t *t)
{
    vehicle_motion_system_t candidate;
    vehicle_motion_telemetry_t candidate_telemetry;
    int rc;

    if (sys == NULL || in == NULL || t == NULL) return -1;
    /* Transactional update: no caller-visible state changes unless every subsystem succeeds. */
    candidate = *sys;
    memset(&candidate_telemetry, 0, sizeof(candidate_telemetry));
    rc = vehicle_motion_system_step_inplace(&candidate, in, control_dt, &candidate_telemetry);
    if (rc != 0) return rc;
    *sys = candidate;
    *t = candidate_telemetry;
    return 0;
}

void vehicle_motion_telemetry_write_header(void *file_handle)
{
    FILE *f = (FILE *)file_handle;
    if (f == NULL) return;
    fprintf(f,
      "schema_version,time_s,sequence,x_m,y_m,u_mps,v_mps,w_mps,speed_mps,ax_mps2,ay_mps2,az_mps2,roll_deg,pitch_deg,yaw_deg,roll_rate_degps,pitch_rate_degps,yaw_rate_degps,FL_Fz_N,FR_Fz_N,RL_Fz_N,RR_Fz_N,FL_friction_util,FR_friction_util,RL_friction_util,RR_friction_util,steering_deg,accelerator_0_1,brake_0_1,road_mu,steering_target_deg,requested_front_motor_torque_Nm,requested_rear_motor_torque_Nm,applied_front_motor_torque_Nm,applied_rear_motor_torque_Nm,front_motor_speed_radps,rear_motor_speed_radps,front_motor_mechanical_power_W,rear_motor_mechanical_power_W,battery_soc_pct,battery_ocv_V,battery_voltage_V,battery_current_A,battery_terminal_power_W,battery_internal_loss_W,battery_temp_true_C,battery_temp_reported_C,observer_temp_C,thermal_residual_C,voltage_residual_V,terminal_power_residual_W,conversion_residual_W,soc_current_residual,discharge_limit_W,charge_limit_W,actual_regen_wheel_torque_Nm,FL_brake_torque_Nm,FR_brake_torque_Nm,RL_brake_torque_Nm,RR_brake_torque_Nm,powertrain_limit_flags,integrity_flags,persistent_integrity_flags,motion_flags,motion_verdict,motion_mode\n");
}

int vehicle_motion_telemetry_write_row(void *file_handle,
                                       const vehicle_motion_telemetry_t *t)
{
    FILE *f = (FILE *)file_handle;
    const double d2r = 180.0 / EV14_PI;
    if (f == NULL || t == NULL) return -1;
#define WD(v) do { if (fprintf(f, "%.8g,", (double)(v)) < 0) return -2; } while (0)
#define WU(v) do { if (fprintf(f, "%u,", (unsigned int)(v)) < 0) return -2; } while (0)
#define WH(v) do { if (fprintf(f, "0x%08x,", (unsigned int)(v)) < 0) return -2; } while (0)
    WU(MOTION_LOG_SCHEMA_VERSION);
    WD(t->time_s); WU(t->sequence);
    WD(t->state.x_m); WD(t->state.y_m); WD(t->state.u_mps); WD(t->state.v_mps); WD(t->state.w_mps);
    WD(hypot(t->state.u_mps, t->state.v_mps));
    WD(t->vehicle.ax_body_mps2); WD(t->vehicle.ay_body_mps2); WD(t->vehicle.az_body_mps2);
    WD(t->state.roll_rad * d2r); WD(t->state.pitch_rad * d2r); WD(t->state.yaw_rad * d2r);
    WD(t->state.p_radps * d2r); WD(t->state.q_radps * d2r); WD(t->state.r_radps * d2r);
    WD(t->vehicle.tire_normal_load_N[0]); WD(t->vehicle.tire_normal_load_N[1]);
    WD(t->vehicle.tire_normal_load_N[2]); WD(t->vehicle.tire_normal_load_N[3]);
    WD(t->vehicle.friction_utilization[0]); WD(t->vehicle.friction_utilization[1]);
    WD(t->vehicle.friction_utilization[2]); WD(t->vehicle.friction_utilization[3]);
    WD(t->steering_angle_rad * d2r); WD(t->accelerator_0_1); WD(t->brake_0_1); WD(t->road_friction); WD(t->steering_target_angle_rad * d2r);
    WD(t->powertrain.requested_front_motor_torque_nm); WD(t->powertrain.requested_rear_motor_torque_nm);
    WD(t->powertrain.applied_front_motor_torque_nm); WD(t->powertrain.applied_rear_motor_torque_nm);
    WD(t->powertrain.front_motor_speed_radps); WD(t->powertrain.rear_motor_speed_radps);
    WD(t->powertrain.front_motor_mechanical_power_w); WD(t->powertrain.rear_motor_mechanical_power_w);
    WD(t->powertrain.battery_soc_0_1 * 100.0); WD(t->powertrain.battery_ocv_v);
    WD(t->powertrain.battery_voltage_v); WD(t->powertrain.battery_current_a);
    WD(t->powertrain.battery_terminal_power_w); WD(t->powertrain.battery_internal_loss_w);
    WD(t->powertrain.battery_temperature_c); WD(t->battery_temperature_reported_c);
    WD(t->integrity.estimated_temperature_c); WD(t->integrity.thermal_residual_c);
    WD(t->integrity.voltage_residual_v); WD(t->integrity.terminal_power_residual_w);
    WD(t->integrity.conversion_residual_w); WD(t->integrity.soc_current_residual_0_1);
    WD(t->powertrain.battery_discharge_limit_w); WD(t->powertrain.battery_charge_limit_w);
    WD(t->powertrain.actual_regen_wheel_torque_nm);
    WD(t->powertrain.front_friction_brake_torque_nm[0]);
    WD(t->powertrain.front_friction_brake_torque_nm[1]);
    WD(t->powertrain.front_friction_brake_torque_nm[2]);
    WD(t->powertrain.front_friction_brake_torque_nm[3]);
    WH(t->powertrain.limit_flags); WH(t->integrity.immediate_flags);
    WH(t->integrity.persistent_flags); WH(t->motion.flags); WU(t->motion.verdict);
    if (fprintf(f, "%s\n", ev14_supervisor_mode_name(t->mode)) < 0) return -2;
#undef WD
#undef WU
#undef WH
    return 0;
}
