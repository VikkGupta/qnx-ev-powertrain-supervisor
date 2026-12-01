#include "ev14_model.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define EV14_EPS 1.0e-9
#define EV14_MAX_STEP_S 0.010

static double clampd(double value, double lo, double hi)
{
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

static double sign_nonzero(double value, double fallback)
{
    if (value > EV14_EPS) return 1.0;
    if (value < -EV14_EPS) return -1.0;
    if (fallback > EV14_EPS) return 1.0;
    if (fallback < -EV14_EPS) return -1.0;
    return 0.0;
}

static int finite_array(const double *values, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i) {
        if (!isfinite(values[i])) return 0;
    }
    return 1;
}

void ev14_params_default(ev14_params_t *p)
{
    if (p == NULL) return;
    memset(p, 0, sizeof(*p));

    p->mass_total_kg = 2000.0;
    p->mass_sprung_kg = 1812.0;
    p->mass_unsprung_kg[EV14_W_FL] = 46.0;
    p->mass_unsprung_kg[EV14_W_FR] = 46.0;
    p->mass_unsprung_kg[EV14_W_RL] = 48.0;
    p->mass_unsprung_kg[EV14_W_RR] = 48.0;
    p->gravity_mps2 = 9.81;
    p->wheel_inertia_kgm2[EV14_W_FL] = 1.6;
    p->wheel_inertia_kgm2[EV14_W_FR] = 1.6;
    p->wheel_inertia_kgm2[EV14_W_RL] = 1.6;
    p->wheel_inertia_kgm2[EV14_W_RR] = 1.6;
    p->Ixx_kgm2 = 680.0;
    p->Iyy_kgm2 = 3000.0;
    p->Izz_kgm2 = 3315.0;

    p->wheel_x_m[EV14_W_FL] = 1.4554635762;
    p->wheel_x_m[EV14_W_FR] = 1.4554635762;
    p->wheel_x_m[EV14_W_RL] = -1.4945364238;
    p->wheel_x_m[EV14_W_RR] = -1.4945364238;
    p->wheel_y_m[EV14_W_FL] = 0.810;
    p->wheel_y_m[EV14_W_FR] = -0.810;
    p->wheel_y_m[EV14_W_RL] = 0.805;
    p->wheel_y_m[EV14_W_RR] = -0.805;
    p->cg_height_m = 0.5538631347;
    p->static_normal_load_N[EV14_W_FL] = 4954.05;
    p->static_normal_load_N[EV14_W_FR] = 4954.05;
    p->static_normal_load_N[EV14_W_RL] = 4855.95;
    p->static_normal_load_N[EV14_W_RR] = 4855.95;

    p->spring_rate_Npm[EV14_W_FL] = 35000.0;
    p->spring_rate_Npm[EV14_W_FR] = 35000.0;
    p->spring_rate_Npm[EV14_W_RL] = 37000.0;
    p->spring_rate_Npm[EV14_W_RR] = 37000.0;
    p->damper_Nspm[EV14_W_FL] = 2800.0;
    p->damper_Nspm[EV14_W_FR] = 2800.0;
    p->damper_Nspm[EV14_W_RL] = 3000.0;
    p->damper_Nspm[EV14_W_RR] = 3000.0;
    p->antiroll_front_Nmrad = 18000.0;
    p->antiroll_rear_Nmrad = 14000.0;
    p->bump_engage_m[EV14_W_FL] = 0.070;
    p->bump_engage_m[EV14_W_FR] = 0.070;
    p->bump_engage_m[EV14_W_RL] = 0.070;
    p->bump_engage_m[EV14_W_RR] = 0.070;
    p->rebound_engage_m[EV14_W_FL] = 0.080;
    p->rebound_engage_m[EV14_W_FR] = 0.080;
    p->rebound_engage_m[EV14_W_RL] = 0.080;
    p->rebound_engage_m[EV14_W_RR] = 0.080;
    p->bump_rate_Npm[EV14_W_FL] = 300000.0;
    p->bump_rate_Npm[EV14_W_FR] = 300000.0;
    p->bump_rate_Npm[EV14_W_RL] = 300000.0;
    p->bump_rate_Npm[EV14_W_RR] = 300000.0;
    p->rebound_rate_Npm[EV14_W_FL] = 180000.0;
    p->rebound_rate_Npm[EV14_W_FR] = 180000.0;
    p->rebound_rate_Npm[EV14_W_RL] = 180000.0;
    p->rebound_rate_Npm[EV14_W_RR] = 180000.0;
    p->suspension_friction_N[EV14_W_FL] = 40.0;
    p->suspension_friction_N[EV14_W_FR] = 40.0;
    p->suspension_friction_N[EV14_W_RL] = 40.0;
    p->suspension_friction_N[EV14_W_RR] = 40.0;

    p->tire_radius_m = 0.338;
    p->tire_vertical_rate_Npm = 270000.0;
    p->tire_vertical_damping_Nspm = 150.0;
    p->longitudinal_slip_stiffness_N = 100000.0;
    p->lateral_cornering_stiffness_Nprad = 70000.0;
    p->camber_thrust_Nprad = 2500.0;
    p->static_camber_rad[EV14_W_FL] = -0.5 * EV14_DEG_TO_RAD;
    p->static_camber_rad[EV14_W_FR] = -0.5 * EV14_DEG_TO_RAD;
    p->static_camber_rad[EV14_W_RL] = -1.0 * EV14_DEG_TO_RAD;
    p->static_camber_rad[EV14_W_RR] = -1.0 * EV14_DEG_TO_RAD;
    p->friction_default = 0.95;

    p->wheelbase_m = 2.95;
    p->steering_limit_rad = 35.0 * EV14_DEG_TO_RAD;
    p->front_gear_ratio = 9.0;
    p->rear_gear_ratio = 9.0;
    p->front_gear_efficiency = 0.97;
    p->rear_gear_efficiency = 0.97;
    p->front_motor_torque_max_Nm = 200.0;
    p->rear_motor_torque_max_Nm = 280.0;
    p->front_motor_regen_max_Nm = 160.0;
    p->rear_motor_regen_max_Nm = 220.0;
    p->front_motor_power_max_W = 90000.0;
    p->rear_motor_power_max_W = 135000.0;
    p->front_motor_speed_max_radps = 16000.0 * (2.0 * EV14_PI / 60.0);
    p->rear_motor_speed_max_radps = 16000.0 * (2.0 * EV14_PI / 60.0);
    p->front_brake_torque_max_Nm = 3000.0;
    p->rear_brake_torque_max_Nm = 2400.0;

    p->drag_coefficient = 0.23;
    p->frontal_area_m2 = 2.35;
    p->air_density_kgpm3 = 1.225;
    p->aero_centre_height_m = 0.45;
    p->rolling_resistance_coefficient = 0.012;
    p->integration_step_s = 0.001;
    p->low_speed_regularization_mps = 2.0;
}

void ev14_state_zero(ev14_state_t *s, double initial_speed_mps, const ev14_params_t *p)
{
    int i;
    if (s == NULL) return;
    memset(s, 0, sizeof(*s));
    s->u_mps = initial_speed_mps;
    if (p != NULL && p->tire_radius_m > 0.0) {
        for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
            s->wheel_omega_radps[i] = initial_speed_mps / p->tire_radius_m;
        }
    }
}

void ev14_input_default(ev14_input_t *input, const ev14_params_t *p)
{
    int i;
    if (input == NULL) return;
    memset(input, 0, sizeof(*input));
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        input->road_friction[i] = (p != NULL) ? p->friction_default : 0.95;
    }
}

int ev14_params_validate(const ev14_params_t *p)
{
    int i;
    double unsprung_sum = 0.0;
    double load_sum = 0.0;
    const double scalar_values[] = {
        p ? p->mass_total_kg : 0.0, p ? p->mass_sprung_kg : 0.0,
        p ? p->gravity_mps2 : 0.0, p ? p->Ixx_kgm2 : 0.0,
        p ? p->Iyy_kgm2 : 0.0, p ? p->Izz_kgm2 : 0.0,
        p ? p->cg_height_m : 0.0, p ? p->antiroll_front_Nmrad : 0.0,
        p ? p->antiroll_rear_Nmrad : 0.0, p ? p->tire_radius_m : 0.0,
        p ? p->tire_vertical_rate_Npm : 0.0, p ? p->tire_vertical_damping_Nspm : 0.0,
        p ? p->longitudinal_slip_stiffness_N : 0.0,
        p ? p->lateral_cornering_stiffness_Nprad : 0.0,
        p ? p->camber_thrust_Nprad : 0.0, p ? p->friction_default : 0.0,
        p ? p->wheelbase_m : 0.0, p ? p->steering_limit_rad : 0.0,
        p ? p->front_gear_ratio : 0.0, p ? p->rear_gear_ratio : 0.0,
        p ? p->front_gear_efficiency : 0.0, p ? p->rear_gear_efficiency : 0.0,
        p ? p->front_motor_torque_max_Nm : 0.0, p ? p->rear_motor_torque_max_Nm : 0.0,
        p ? p->front_motor_regen_max_Nm : 0.0, p ? p->rear_motor_regen_max_Nm : 0.0,
        p ? p->front_motor_power_max_W : 0.0, p ? p->rear_motor_power_max_W : 0.0,
        p ? p->front_motor_speed_max_radps : 0.0, p ? p->rear_motor_speed_max_radps : 0.0,
        p ? p->front_brake_torque_max_Nm : 0.0, p ? p->rear_brake_torque_max_Nm : 0.0,
        p ? p->drag_coefficient : 0.0, p ? p->frontal_area_m2 : 0.0,
        p ? p->air_density_kgpm3 : 0.0, p ? p->aero_centre_height_m : 0.0,
        p ? p->rolling_resistance_coefficient : 0.0,
        p ? p->integration_step_s : 0.0, p ? p->low_speed_regularization_mps : 0.0
    };
    if (p == NULL || !finite_array(scalar_values, sizeof(scalar_values) / sizeof(scalar_values[0]))) return 0;
    if (!finite_array(p->mass_unsprung_kg, EV14_WHEEL_COUNT) ||
        !finite_array(p->wheel_inertia_kgm2, EV14_WHEEL_COUNT) ||
        !finite_array(p->wheel_x_m, EV14_WHEEL_COUNT) ||
        !finite_array(p->wheel_y_m, EV14_WHEEL_COUNT) ||
        !finite_array(p->static_normal_load_N, EV14_WHEEL_COUNT) ||
        !finite_array(p->spring_rate_Npm, EV14_WHEEL_COUNT) ||
        !finite_array(p->damper_Nspm, EV14_WHEEL_COUNT) ||
        !finite_array(p->bump_engage_m, EV14_WHEEL_COUNT) ||
        !finite_array(p->rebound_engage_m, EV14_WHEEL_COUNT) ||
        !finite_array(p->bump_rate_Npm, EV14_WHEEL_COUNT) ||
        !finite_array(p->rebound_rate_Npm, EV14_WHEEL_COUNT) ||
        !finite_array(p->suspension_friction_N, EV14_WHEEL_COUNT) ||
        !finite_array(p->static_camber_rad, EV14_WHEEL_COUNT)) return 0;
    if (!(p->mass_total_kg >= 100.0 && p->mass_total_kg <= 10000.0 &&
          p->mass_sprung_kg >= 50.0 && p->mass_sprung_kg <= 9500.0 &&
          p->gravity_mps2 >= 1.0 && p->gravity_mps2 <= 20.0 &&
          p->Ixx_kgm2 > 0.0 && p->Ixx_kgm2 <= 1.0e7 &&
          p->Iyy_kgm2 > 0.0 && p->Iyy_kgm2 <= 1.0e7 &&
          p->Izz_kgm2 > 0.0 && p->Izz_kgm2 <= 1.0e7 &&
          p->cg_height_m > 0.0 && p->cg_height_m <= 2.5 &&
          p->friction_default >= 0.05 && p->friction_default <= 1.5 &&
          p->wheelbase_m >= 1.5 && p->wheelbase_m <= 8.0 &&
          p->steering_limit_rad > 0.0 && p->steering_limit_rad <= 0.7853981633974483 &&
          p->integration_step_s >= 0.0001 && p->integration_step_s <= 0.01 &&
          p->low_speed_regularization_mps >= 0.1 && p->low_speed_regularization_mps <= 20.0)) return 0;
    if (!(p->mass_total_kg > 0.0 && p->mass_sprung_kg > 0.0 &&
          p->gravity_mps2 > 0.0 && p->Ixx_kgm2 > 0.0 &&
          p->Iyy_kgm2 > 0.0 && p->Izz_kgm2 > 0.0 &&
          p->tire_radius_m >= 0.10 && p->tire_radius_m <= 1.50 && p->tire_vertical_rate_Npm > 0.0 &&
          p->longitudinal_slip_stiffness_N > 0.0 &&
          p->lateral_cornering_stiffness_Nprad > 0.0 &&
          p->wheelbase_m > 0.0 && p->steering_limit_rad > 0.0 &&
          p->integration_step_s > 0.0 && p->low_speed_regularization_mps > 0.0 &&
          p->friction_default > 0.0)) return 0;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        if (!(p->mass_unsprung_kg[i] > 0.0 && p->mass_unsprung_kg[i] <= 1000.0 &&
              p->wheel_inertia_kgm2[i] > 0.0 && p->wheel_inertia_kgm2[i] <= 1000.0 &&
              p->static_normal_load_N[i] > 0.0 && p->static_normal_load_N[i] <= 50000.0 &&
              fabs(p->wheel_x_m[i]) <= 10.0 && fabs(p->wheel_y_m[i]) <= 10.0 &&
              p->spring_rate_Npm[i] > 0.0 && p->spring_rate_Npm[i] <= 2.0e6 &&
              p->damper_Nspm[i] >= 0.0 && p->damper_Nspm[i] <= 1.0e6 &&
              p->bump_engage_m[i] > 0.0 && p->bump_engage_m[i] <= 1.0 &&
              p->rebound_engage_m[i] > 0.0 && p->rebound_engage_m[i] <= 1.0 &&
              p->bump_rate_Npm[i] >= 0.0 && p->bump_rate_Npm[i] <= 1.0e7 &&
              p->rebound_rate_Npm[i] >= 0.0 && p->rebound_rate_Npm[i] <= 1.0e7 &&
              p->suspension_friction_N[i] >= 0.0 && p->suspension_friction_N[i] <= 5000.0 &&
              fabs(p->static_camber_rad[i]) <= 0.5)) return 0;
        unsprung_sum += p->mass_unsprung_kg[i];
        load_sum += p->static_normal_load_N[i];
    }
    if (fabs((p->mass_sprung_kg + unsprung_sum) - p->mass_total_kg) > 1.0) return 0;
    if (fabs(load_sum - p->mass_total_kg * p->gravity_mps2) > 100.0) return 0;
    if (!(p->tire_vertical_damping_Nspm >= 0.0 && p->camber_thrust_Nprad >= 0.0 &&
          p->antiroll_front_Nmrad >= 0.0 && p->antiroll_rear_Nmrad >= 0.0 &&
          p->front_gear_ratio > 0.0 && p->rear_gear_ratio > 0.0 &&
          p->front_gear_efficiency > 0.0 && p->front_gear_efficiency <= 1.0 &&
          p->rear_gear_efficiency > 0.0 && p->rear_gear_efficiency <= 1.0 &&
          p->front_motor_torque_max_Nm > 0.0 && p->front_motor_torque_max_Nm <= 1.0e6 &&
          p->rear_motor_torque_max_Nm > 0.0 && p->rear_motor_torque_max_Nm <= 1.0e6 &&
          p->front_motor_regen_max_Nm >= 0.0 && p->front_motor_regen_max_Nm <= 1.0e6 &&
          p->rear_motor_regen_max_Nm >= 0.0 && p->rear_motor_regen_max_Nm <= 1.0e6 &&
          p->front_motor_power_max_W > 0.0 && p->front_motor_power_max_W <= 1.0e8 &&
          p->rear_motor_power_max_W > 0.0 && p->rear_motor_power_max_W <= 1.0e8 &&
          p->front_motor_speed_max_radps > 0.0 && p->rear_motor_speed_max_radps > 0.0 &&
          p->front_brake_torque_max_Nm > 0.0 && p->front_brake_torque_max_Nm <= 1.0e6 &&
          p->rear_brake_torque_max_Nm > 0.0 && p->rear_brake_torque_max_Nm <= 1.0e6 &&
          p->drag_coefficient >= 0.0 && p->drag_coefficient <= 2.0 &&
          p->frontal_area_m2 > 0.0 && p->frontal_area_m2 <= 15.0 &&
          p->air_density_kgpm3 > 0.1 && p->air_density_kgpm3 <= 2.0 &&
          p->aero_centre_height_m >= 0.0 && p->aero_centre_height_m <= 5.0 &&
          p->rolling_resistance_coefficient >= 0.0 && p->rolling_resistance_coefficient <= 0.2)) return 0;
    return 1;
}

int ev14_state_validate(const ev14_state_t *s)
{
    if (s == NULL) return 0;
    if (!isfinite(s->x_m) || !isfinite(s->y_m) || !isfinite(s->z_m) ||
        !isfinite(s->roll_rad) || !isfinite(s->pitch_rad) || !isfinite(s->yaw_rad) ||
        !isfinite(s->u_mps) || !isfinite(s->v_mps) || !isfinite(s->w_mps) ||
        !isfinite(s->p_radps) || !isfinite(s->q_radps) || !isfinite(s->r_radps)) return 0;
    if (!finite_array(s->wheel_z_m, EV14_WHEEL_COUNT) ||
        !finite_array(s->wheel_vz_mps, EV14_WHEEL_COUNT) ||
        !finite_array(s->wheel_angle_rad, EV14_WHEEL_COUNT) ||
        !finite_array(s->wheel_omega_radps, EV14_WHEEL_COUNT)) return 0;
    /* Broad passenger-vehicle envelopes; deliberately not nominal operating limits. */
    if (fabs(s->x_m) > 1.0e8 || fabs(s->y_m) > 1.0e8 || fabs(s->z_m) > 10.0 ||
        fabs(s->roll_rad) > 12.566370614359172 || fabs(s->pitch_rad) > 12.566370614359172 ||
        fabs(s->yaw_rad) > 1.0e12 || fabs(s->u_mps) > 150.0 ||
        fabs(s->v_mps) > 150.0 || fabs(s->w_mps) > 50.0 ||
        fabs(s->p_radps) > 100.0 || fabs(s->q_radps) > 100.0 || fabs(s->r_radps) > 100.0) return 0;
    {
        int i;
        for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
            if (fabs(s->wheel_z_m[i]) > 2.0 || fabs(s->wheel_vz_mps[i]) > 500.0 ||
                fabs(s->wheel_angle_rad[i]) > 1.0e12 || fabs(s->wheel_omega_radps[i]) > 2000.0) return 0;
        }
    }
    return 1;
}

static double first_order_motor_torque(double requested, double motor_speed,
                                      double max_drive, double max_regen,
                                      double max_power, double max_speed)
{
    double limit;
    if (!isfinite(requested) || !isfinite(motor_speed)) return 0.0;
    if (fabs(motor_speed) >= max_speed) return 0.0;
    if (requested >= 0.0) {
        limit = max_drive;
        if (fabs(motor_speed) > 1.0) {
            double power_limit = max_power / fabs(motor_speed);
            if (power_limit < limit) limit = power_limit;
        }
        return clampd(requested, 0.0, limit);
    }
    return -clampd(-requested, 0.0, max_regen);
}

static void state_add_scaled(ev14_state_t *dst, const ev14_state_t *a,
                             const ev14_state_t *b, double scale)
{
    int i;
    dst->x_m = a->x_m + scale * b->x_m;
    dst->y_m = a->y_m + scale * b->y_m;
    dst->z_m = a->z_m + scale * b->z_m;
    dst->roll_rad = a->roll_rad + scale * b->roll_rad;
    dst->pitch_rad = a->pitch_rad + scale * b->pitch_rad;
    dst->yaw_rad = a->yaw_rad + scale * b->yaw_rad;
    dst->u_mps = a->u_mps + scale * b->u_mps;
    dst->v_mps = a->v_mps + scale * b->v_mps;
    dst->w_mps = a->w_mps + scale * b->w_mps;
    dst->p_radps = a->p_radps + scale * b->p_radps;
    dst->q_radps = a->q_radps + scale * b->q_radps;
    dst->r_radps = a->r_radps + scale * b->r_radps;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        dst->wheel_z_m[i] = a->wheel_z_m[i] + scale * b->wheel_z_m[i];
        dst->wheel_vz_mps[i] = a->wheel_vz_mps[i] + scale * b->wheel_vz_mps[i];
        dst->wheel_angle_rad[i] = a->wheel_angle_rad[i] + scale * b->wheel_angle_rad[i];
        dst->wheel_omega_radps[i] = a->wheel_omega_radps[i] + scale * b->wheel_omega_radps[i];
    }
}

static void state_weighted_sum(ev14_state_t *dst, const ev14_state_t *base,
                               const ev14_state_t *k1, const ev14_state_t *k2,
                               const ev14_state_t *k3, const ev14_state_t *k4,
                               double dt)
{
    int i;
#define EV14_RK4_FIELD(f) dst->f = base->f + (dt / 6.0) * (k1->f + 2.0*k2->f + 2.0*k3->f + k4->f)
    EV14_RK4_FIELD(x_m); EV14_RK4_FIELD(y_m); EV14_RK4_FIELD(z_m);
    EV14_RK4_FIELD(roll_rad); EV14_RK4_FIELD(pitch_rad); EV14_RK4_FIELD(yaw_rad);
    EV14_RK4_FIELD(u_mps); EV14_RK4_FIELD(v_mps); EV14_RK4_FIELD(w_mps);
    EV14_RK4_FIELD(p_radps); EV14_RK4_FIELD(q_radps); EV14_RK4_FIELD(r_radps);
#undef EV14_RK4_FIELD
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        dst->wheel_z_m[i] = base->wheel_z_m[i] + (dt / 6.0) *
            (k1->wheel_z_m[i] + 2.0*k2->wheel_z_m[i] + 2.0*k3->wheel_z_m[i] + k4->wheel_z_m[i]);
        dst->wheel_vz_mps[i] = base->wheel_vz_mps[i] + (dt / 6.0) *
            (k1->wheel_vz_mps[i] + 2.0*k2->wheel_vz_mps[i] + 2.0*k3->wheel_vz_mps[i] + k4->wheel_vz_mps[i]);
        dst->wheel_angle_rad[i] = base->wheel_angle_rad[i] + (dt / 6.0) *
            (k1->wheel_angle_rad[i] + 2.0*k2->wheel_angle_rad[i] + 2.0*k3->wheel_angle_rad[i] + k4->wheel_angle_rad[i]);
        dst->wheel_omega_radps[i] = base->wheel_omega_radps[i] + (dt / 6.0) *
            (k1->wheel_omega_radps[i] + 2.0*k2->wheel_omega_radps[i] + 2.0*k3->wheel_omega_radps[i] + k4->wheel_omega_radps[i]);
    }
}

int ev14_evaluate(const ev14_params_t *p, const ev14_state_t *s,
                  const ev14_input_t *in, ev14_state_t *d, ev14_output_t *o)
{
    double fz_tire_inc[EV14_WHEEL_COUNT];
    double nload[EV14_WHEEL_COUNT];
    double steer[EV14_WHEEL_COUNT];
    double sum_fx = 0.0, sum_fy = 0.0, sum_fz_susp = 0.0;
    double mx = 0.0, my = 0.0, mz = 0.0;
    double delta, mu, fx0, fy0, ellipse, denom;
    double vx_b, vy_b, vz_b;
    double vx_w, vy_w, kappa, alpha;
    double motor_torque_front, motor_torque_rear;
    double front_motor_speed, rear_motor_speed;
    double drive_torque[EV14_WHEEL_COUNT], brake_signed[EV14_WHEEL_COUNT];
    double accel_x, accel_y, accel_z, accel_p, accel_q, accel_r;
    double roll, pitch, yaw, cr, sr, cp, sp, cy, sy;
    double r11, r12, r13, r21, r22, r23, r31, r32, r33;
    double u, v, w, bp, bq, br;
    double aero_drag, rolling_force, z_aero_rel;
    double total_mass;
    int i;

    if (!ev14_params_validate(p) || !ev14_state_validate(s) || in == NULL || d == NULL) return -1;
    if (!isfinite(in->steering_angle_rad) || !isfinite(in->front_motor_torque_Nm) ||
        !isfinite(in->rear_motor_torque_Nm) || !isfinite(in->road_grade_rad) ||
        !isfinite(in->road_bank_rad)) return -1;
    if (!finite_array(in->brake_torque_Nm, EV14_WHEEL_COUNT) ||
        !finite_array(in->road_height_m, EV14_WHEEL_COUNT) ||
        !finite_array(in->road_friction, EV14_WHEEL_COUNT)) return -1;

    memset(d, 0, sizeof(*d));
    if (o != NULL) memset(o, 0, sizeof(*o));

    roll = s->roll_rad; pitch = s->pitch_rad; yaw = s->yaw_rad;
    cr = cos(roll); sr = sin(roll); cp = cos(pitch); sp = sin(pitch);
    cy = cos(yaw); sy = sin(yaw);
    /* R = Rz(yaw) * Ry(pitch) * Rx(roll), body velocity -> world velocity. */
    r11 = cy * cp; r12 = cy * sp * sr - sy * cr; r13 = cy * sp * cr + sy * sr;
    r21 = sy * cp; r22 = sy * sp * sr + cy * cr; r23 = sy * sp * cr - cy * sr;
    r31 = -sp;      r32 = cp * sr;                  r33 = cp * cr;

    delta = clampd(in->steering_angle_rad, -p->steering_limit_rad, p->steering_limit_rad);
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) steer[i] = (i < 2) ? delta : 0.0;

    front_motor_speed = 0.5 * (s->wheel_omega_radps[EV14_W_FL] + s->wheel_omega_radps[EV14_W_FR])
                      * p->front_gear_ratio;
    rear_motor_speed = 0.5 * (s->wheel_omega_radps[EV14_W_RL] + s->wheel_omega_radps[EV14_W_RR])
                     * p->rear_gear_ratio;
    motor_torque_front = first_order_motor_torque(in->front_motor_torque_Nm,
        front_motor_speed,
        p->front_motor_torque_max_Nm, p->front_motor_regen_max_Nm,
        p->front_motor_power_max_W, p->front_motor_speed_max_radps);
    motor_torque_rear = first_order_motor_torque(in->rear_motor_torque_Nm,
        rear_motor_speed,
        p->rear_motor_torque_max_Nm, p->rear_motor_regen_max_Nm,
        p->rear_motor_power_max_W, p->rear_motor_speed_max_radps);
    drive_torque[EV14_W_FL] = 0.5 * motor_torque_front * p->front_gear_ratio * p->front_gear_efficiency;
    drive_torque[EV14_W_FR] = drive_torque[EV14_W_FL];
    drive_torque[EV14_W_RL] = 0.5 * motor_torque_rear * p->rear_gear_ratio * p->rear_gear_efficiency;
    drive_torque[EV14_W_RR] = drive_torque[EV14_W_RL];

    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        double corner_z = s->z_m + p->wheel_y_m[i] * roll - p->wheel_x_m[i] * pitch;
        double corner_vz = s->w_mps + p->wheel_y_m[i] * s->p_radps - p->wheel_x_m[i] * s->q_radps;
        double compression = s->wheel_z_m[i] - corner_z;
        double relative_velocity = s->wheel_vz_mps[i] - corner_vz;
        double f_susp = p->spring_rate_Npm[i] * compression + p->damper_Nspm[i] * relative_velocity;
        double tire_increment;
        double brake_limit = (i < 2) ? p->front_brake_torque_max_Nm : p->rear_brake_torque_max_Nm;
        double brake_mag = clampd(in->brake_torque_Nm[i], 0.0, brake_limit);
        double contact_z = -p->cg_height_m;

        if (compression > p->bump_engage_m[i]) {
            f_susp += p->bump_rate_Npm[i] * (compression - p->bump_engage_m[i]);
        } else if (compression < -p->rebound_engage_m[i]) {
            f_susp -= p->rebound_rate_Npm[i] * (-compression - p->rebound_engage_m[i]);
        }
        if (fabs(relative_velocity) > 1.0e-5) {
            f_susp += p->suspension_friction_N[i] * tanh(relative_velocity / 0.02);
        }
        sum_fz_susp += f_susp;
        mx += p->wheel_y_m[i] * f_susp;
        my -= p->wheel_x_m[i] * f_susp;

        tire_increment = p->tire_vertical_rate_Npm * (in->road_height_m[i] - s->wheel_z_m[i])
                       - p->tire_vertical_damping_Nspm * s->wheel_vz_mps[i];
        nload[i] = clampd(p->static_normal_load_N[i] + tire_increment, 0.0,
                          2.5 * p->static_normal_load_N[i]);
        fz_tire_inc[i] = nload[i] - p->static_normal_load_N[i];

        /* Contact-patch velocity: Vcp = Vcg + omega x rcp. */
        vx_b = s->u_mps + s->q_radps * contact_z - s->r_radps * p->wheel_y_m[i];
        vy_b = s->v_mps + s->r_radps * p->wheel_x_m[i] - s->p_radps * contact_z;
        vz_b = s->w_mps + s->p_radps * p->wheel_y_m[i] - s->q_radps * p->wheel_x_m[i];
        (void)vz_b;
        if (i < 2) {
            vx_w = cos(steer[i]) * vx_b + sin(steer[i]) * vy_b;
            vy_w = -sin(steer[i]) * vx_b + cos(steer[i]) * vy_b;
        } else {
            vx_w = vx_b;
            vy_w = vy_b;
        }
        denom = fmax(fabs(vx_w), p->low_speed_regularization_mps);
        kappa = (p->tire_radius_m * s->wheel_omega_radps[i] - vx_w) / denom;
        alpha = atan2(vy_w, denom);
        mu = (in->road_friction[i] > 0.0) ? in->road_friction[i] : p->friction_default;
        if (mu > 2.0) mu = 2.0;
        fx0 = p->longitudinal_slip_stiffness_N * kappa;
        fy0 = -p->lateral_cornering_stiffness_Nprad * alpha
              + p->camber_thrust_Nprad * p->static_camber_rad[i] * sign_nonzero(p->wheel_y_m[i], 1.0);
        ellipse = hypot(fx0, fy0);
        if (nload[i] <= 0.0 || mu <= 0.0) {
            fx0 = 0.0; fy0 = 0.0;
        } else if (ellipse > mu * nload[i]) {
            double scale = (mu * nload[i]) / ellipse;
            fx0 *= scale;
            fy0 *= scale;
        }
        /* Wheel-frame forces are rotated back into body axes below. */
        /* Accumulate without requiring an output buffer. */
        if (i < 2) {
            sum_fx += cos(steer[i]) * fx0 - sin(steer[i]) * fy0;
            sum_fy += sin(steer[i]) * fx0 + cos(steer[i]) * fy0;
        } else {
            sum_fx += fx0;
            sum_fy += fy0;
        }
        /* Contact-patch horizontal force moments about sprung CG. */
        mx += -contact_z * (i < 2 ? (sin(steer[i]) * fx0 + cos(steer[i]) * fy0) : fy0);
        my += contact_z * (i < 2 ? (cos(steer[i]) * fx0 - sin(steer[i]) * fy0) : fx0);
        mz += p->wheel_x_m[i] * (i < 2 ? (sin(steer[i]) * fx0 + cos(steer[i]) * fy0) : fy0)
            - p->wheel_y_m[i] * (i < 2 ? (cos(steer[i]) * fx0 - sin(steer[i]) * fy0) : fx0);

        brake_signed[i] = brake_mag * sign_nonzero(s->wheel_omega_radps[i], vx_w / p->tire_radius_m);
        if (brake_signed[i] == 0.0 && brake_mag > 0.0) brake_signed[i] = brake_mag;

        if (o != NULL) {
            o->tire_fx_wheel_N[i] = fx0;
            o->tire_fy_wheel_N[i] = fy0;
            o->tire_fx_body_N[i] = (i < 2) ? (cos(steer[i]) * fx0 - sin(steer[i]) * fy0) : fx0;
            o->tire_fy_body_N[i] = (i < 2) ? (sin(steer[i]) * fx0 + cos(steer[i]) * fy0) : fy0;
            o->tire_normal_load_N[i] = nload[i];
            o->longitudinal_slip[i] = kappa;
            o->lateral_slip_angle_rad[i] = alpha;
            o->suspension_force_body_N[i] = f_susp;
            o->suspension_travel_m[i] = compression;
            o->wheel_drive_torque_Nm[i] = drive_torque[i];
            o->wheel_brake_torque_signed_Nm[i] = brake_signed[i];
            o->friction_utilization[i] = (nload[i] > 0.0) ? hypot(fx0, fy0) / (mu * nload[i]) : 0.0;
        }

        d->wheel_z_m[i] = s->wheel_vz_mps[i];
        d->wheel_vz_mps[i] = (-f_susp + fz_tire_inc[i]) / p->mass_unsprung_kg[i];
        d->wheel_angle_rad[i] = s->wheel_omega_radps[i];
        d->wheel_omega_radps[i] = (drive_torque[i] - brake_signed[i] - p->tire_radius_m * fx0) / p->wheel_inertia_kgm2[i];
    }

    /* Effective anti-roll-bar couples; spring/damper corner forces are already included. */
    mx -= p->antiroll_front_Nmrad * s->roll_rad;
    mx -= p->antiroll_rear_Nmrad * s->roll_rad;

    total_mass = p->mass_total_kg;
    aero_drag = -0.5 * p->air_density_kgpm3 * p->drag_coefficient * p->frontal_area_m2
                * s->u_mps * fabs(s->u_mps);
    rolling_force = -p->rolling_resistance_coefficient * total_mass * p->gravity_mps2
                    * sign_nonzero(s->u_mps, 0.0);
    sum_fx += aero_drag + rolling_force - total_mass * p->gravity_mps2 * sin(in->road_grade_rad);
    sum_fy += -total_mass * p->gravity_mps2 * sin(in->road_bank_rad);
    z_aero_rel = p->aero_centre_height_m - p->cg_height_m;
    my += z_aero_rel * aero_drag;

    /* Newton-Euler equations in body coordinates; vertical body DOF uses sprung mass. */
    u = s->u_mps; v = s->v_mps; w = s->w_mps;
    bp = s->p_radps; bq = s->q_radps; br = s->r_radps;
    accel_x = sum_fx / total_mass + br * v - bq * w;
    accel_y = sum_fy / total_mass + bp * w - br * u;
    accel_z = sum_fz_susp / p->mass_sprung_kg + bq * v - bp * u;
    accel_p = (mx - (p->Izz_kgm2 - p->Iyy_kgm2) * bq * br) / p->Ixx_kgm2;
    accel_q = (my - (p->Ixx_kgm2 - p->Izz_kgm2) * br * bp) / p->Iyy_kgm2;
    accel_r = (mz - (p->Iyy_kgm2 - p->Ixx_kgm2) * bp * bq) / p->Izz_kgm2;

    /* Position/orientation kinematics. */
    d->x_m = r11 * u + r12 * v + r13 * w;
    d->y_m = r21 * u + r22 * v + r23 * w;
    d->z_m = r31 * u + r32 * v + r33 * w;
    if (fabs(cp) < 1.0e-4) return -2;
    d->roll_rad = bp + tan(pitch) * (bq * sr + br * cr);
    d->pitch_rad = bq * cr - br * sr;
    d->yaw_rad = (bq * sr + br * cr) / cp;
    d->u_mps = accel_x;
    d->v_mps = accel_y;
    d->w_mps = accel_z;
    d->p_radps = accel_p;
    d->q_radps = accel_q;
    d->r_radps = accel_r;

    if (o != NULL) {
        /* Physical acceleration components (Newton force / effective mass), not only body-coordinate velocity derivatives. */
        o->ax_body_mps2 = sum_fx / total_mass;
        o->ay_body_mps2 = sum_fy / total_mass;
        o->az_body_mps2 = sum_fz_susp / p->mass_sprung_kg;
        o->roll_accel_radps2 = accel_p;
        o->pitch_accel_radps2 = accel_q;
        o->yaw_accel_radps2 = accel_r;
    }
    return 0;
}

int ev14_step_rk4(const ev14_params_t *p, ev14_state_t *s,
                  const ev14_input_t *in, double dt, ev14_output_t *o)
{
    ev14_state_t k1, k2, k3, k4, tmp, next;
    int rc;
    if (!ev14_params_validate(p) || !ev14_state_validate(s) || in == NULL ||
        !isfinite(dt) || dt <= 0.0 || dt > EV14_MAX_STEP_S) return -1;
    rc = ev14_evaluate(p, s, in, &k1, NULL); if (rc != 0) return rc;
    state_add_scaled(&tmp, s, &k1, 0.5 * dt);
    rc = ev14_evaluate(p, &tmp, in, &k2, NULL); if (rc != 0) return rc;
    state_add_scaled(&tmp, s, &k2, 0.5 * dt);
    rc = ev14_evaluate(p, &tmp, in, &k3, NULL); if (rc != 0) return rc;
    state_add_scaled(&tmp, s, &k3, dt);
    rc = ev14_evaluate(p, &tmp, in, &k4, NULL); if (rc != 0) return rc;
    state_weighted_sum(&next, s, &k1, &k2, &k3, &k4, dt);
    if (!ev14_state_validate(&next)) return -3;
    *s = next;
    if (o != NULL) {
        rc = ev14_evaluate(p, s, in, &k1, o);
        if (rc != 0) return rc;
    }
    return 0;
}

void ev14_motion_limits_default(ev14_motion_limits_t *l, const ev14_params_t *p)
{
    if (l == NULL) return;
    memset(l, 0, sizeof(*l));
    l->max_road_wheel_angle_rad = (p != NULL) ? p->steering_limit_rad : 35.0 * EV14_DEG_TO_RAD;
    l->friction_utilization_limit = 0.85;
    l->max_longitudinal_accel_mps2 = 4.0;
    l->max_braking_decel_mps2 = 8.0;
    l->max_curvature_rate_inv_mps = 0.20;
    l->max_accel_jerk_mps3 = 8.0;
    l->max_sample_gap_s = 0.10;
}

int ev14_motion_assess(const ev14_params_t *p, const ev14_motion_limits_t *l,
                       const ev14_trajectory_point_t *cur,
                       const ev14_trajectory_point_t *prev,
                       ev14_motion_assessment_t *a)
{
    double dt = 0.0, mu, lateral, total, friction_limit, steer, steering_bound;
    if (a == NULL) return -1;
    memset(a, 0, sizeof(*a));
    if (!ev14_params_validate(p) || l == NULL || cur == NULL ||
        !isfinite(cur->timestamp_s) || !isfinite(cur->x_m) || !isfinite(cur->y_m) ||
        !isfinite(cur->speed_mps) || !isfinite(cur->longitudinal_accel_mps2) ||
        !isfinite(cur->curvature_inv_m) || !isfinite(cur->road_friction) ||
        cur->speed_mps < 0.0 || cur->speed_mps > 150.0 ||
        cur->road_friction < 0.05 || cur->road_friction > 1.5 ||
        !isfinite(l->max_road_wheel_angle_rad) || l->max_road_wheel_angle_rad <= 0.0 ||
        !isfinite(l->friction_utilization_limit) || l->friction_utilization_limit <= 0.0 || l->friction_utilization_limit > 1.0 ||
        !isfinite(l->max_longitudinal_accel_mps2) || l->max_longitudinal_accel_mps2 <= 0.0 ||
        !isfinite(l->max_braking_decel_mps2) || l->max_braking_decel_mps2 <= 0.0 ||
        !isfinite(l->max_curvature_rate_inv_mps) || l->max_curvature_rate_inv_mps <= 0.0 ||
        !isfinite(l->max_accel_jerk_mps3) || l->max_accel_jerk_mps3 <= 0.0 ||
        !isfinite(l->max_sample_gap_s) || l->max_sample_gap_s <= 0.0) {
        a->flags |= EV14_FLAG_INVALID_INPUT;
        a->verdict = EV14_VERDICT_REJECT;
        return 0;
    }
    steer = atan(p->wheelbase_m * cur->curvature_inv_m);
    a->required_steering_angle_rad = steer;
    steering_bound = fmin(l->max_road_wheel_angle_rad, p->steering_limit_rad);
    if (fabs(steer) > steering_bound) a->flags |= EV14_FLAG_KINEMATIC_LIMIT;

    lateral = cur->speed_mps * cur->speed_mps * cur->curvature_inv_m;
    total = hypot(cur->longitudinal_accel_mps2, lateral);
    mu = cur->road_friction;
    friction_limit = l->friction_utilization_limit * mu * p->gravity_mps2;
    a->lateral_accel_mps2 = lateral;
    a->total_accel_mps2 = total;
    a->friction_limit_mps2 = friction_limit;
    if (total > friction_limit || cur->longitudinal_accel_mps2 > l->max_longitudinal_accel_mps2 ||
        cur->longitudinal_accel_mps2 < -l->max_braking_decel_mps2) {
        a->flags |= EV14_FLAG_DYNAMIC_LIMIT;
    }
    if (prev != NULL) {
        if (!isfinite(prev->timestamp_s) || !isfinite(prev->x_m) || !isfinite(prev->y_m) ||
            !isfinite(prev->speed_mps) || !isfinite(prev->curvature_inv_m) ||
            !isfinite(prev->road_friction) || !isfinite(prev->longitudinal_accel_mps2)) {
            a->flags |= EV14_FLAG_INVALID_INPUT;
        } else {
            dt = cur->timestamp_s - prev->timestamp_s;
            if (dt <= 0.0 || dt > l->max_sample_gap_s ||
                fabs(cur->curvature_inv_m - prev->curvature_inv_m) / fmax(dt, EV14_EPS) > l->max_curvature_rate_inv_mps ||
                fabs(cur->longitudinal_accel_mps2 - prev->longitudinal_accel_mps2) / fmax(dt, EV14_EPS) > l->max_accel_jerk_mps3) {
                a->flags |= EV14_FLAG_CONTINUITY;
            }
        }
    }
    if ((a->flags & (EV14_FLAG_INVALID_INPUT | EV14_FLAG_CONTINUITY)) != 0u) {
        a->verdict = EV14_VERDICT_REJECT;
    } else if (a->flags != EV14_FLAG_NONE) {
        a->verdict = EV14_VERDICT_LIMIT;
    } else {
        a->verdict = EV14_VERDICT_ACCEPT;
    }
    return 0;
}
