#include "ev14_powertrain.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define EV14_PT_EPS 1.0e-9
#define EV14_PT_PI 3.14159265358979323846
#define EV14_PT_RPM_TO_RADPS (2.0 * EV14_PT_PI / 60.0)

static double clampd(double x, double lo, double hi)
{
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static double min2(double a, double b) { return (a < b) ? a : b; }

void ev14_powertrain_params_default(ev14_powertrain_params_t *p)
{
    if (p == NULL) return;
    memset(p, 0, sizeof(*p));

    /* Battery group: values copied from the v0.1 nominal EV14 parameter register. */
    p->pack_nominal_voltage_v = 700.0;
    p->ocv_0_v = 620.0;
    p->ocv_50_v = 713.0;
    p->ocv_100_v = 806.0;
    p->capacity_ah = 120.0;
    p->resistance_25c_ohm = 0.035;
    p->resistance_temp_coeff_per_k = 0.006;
    p->max_discharge_current_a = 360.0;
    p->max_charge_current_a = 200.0;
    p->max_discharge_power_w = 250000.0;
    p->max_charge_power_w = 140000.0;
    p->thermal_capacity_j_per_k = 450000.0;
    p->cooling_ua_w_per_k = 100.0;
    p->initial_temperature_c = 25.0;
    p->ambient_temperature_c = 25.0;
    p->initial_soc_0_1 = 0.80;
    p->min_soc_0_1 = 0.05;
    p->max_soc_0_1 = 0.95;
    p->thermal_derate_start_c = 50.0;
    p->thermal_safe_c = 60.0;
    p->auxiliary_power_w = 1500.0;

    /* Powertrain group: dual-motor AWD, open differential per axle. */
    p->front_peak_power_w = 90000.0;
    p->front_continuous_power_w = 55000.0;
    p->front_peak_torque_nm = 200.0;
    p->front_regen_torque_nm = 160.0;
    p->front_max_speed_radps = 16000.0 * EV14_PT_RPM_TO_RADPS;
    p->front_gear_ratio = 9.0;
    p->front_gear_efficiency = 0.97;
    p->front_motor_efficiency = 0.94;
    p->front_regen_efficiency = 0.90;

    p->rear_peak_power_w = 135000.0;
    p->rear_continuous_power_w = 85000.0;
    p->rear_peak_torque_nm = 280.0;
    p->rear_regen_torque_nm = 220.0;
    p->rear_max_speed_radps = 16000.0 * EV14_PT_RPM_TO_RADPS;
    p->rear_gear_ratio = 9.0;
    p->rear_gear_efficiency = 0.97;
    p->rear_motor_efficiency = 0.94;
    p->rear_regen_efficiency = 0.90;

    /* Brake group. */
    p->front_brake_max_nm = 3000.0;
    p->rear_brake_max_nm = 2400.0;
    p->front_brake_bias = 0.62;
    p->brake_actuator_tau_s = 0.03;
    p->brake_torque_slew_nmps = 20000.0;
}

void ev14_powertrain_state_init(ev14_powertrain_state_t *s,
                                const ev14_powertrain_params_t *p)
{
    if (s == NULL) return;
    memset(s, 0, sizeof(*s));
    if (p != NULL) {
        s->soc_0_1 = p->initial_soc_0_1;
        s->battery_temperature_c = p->initial_temperature_c;
    }
}

int ev14_powertrain_params_validate(const ev14_powertrain_params_t *p)
{
    const double values[] = {
        p ? p->pack_nominal_voltage_v : 0.0, p ? p->ocv_0_v : 0.0,
        p ? p->ocv_50_v : 0.0, p ? p->ocv_100_v : 0.0,
        p ? p->capacity_ah : 0.0, p ? p->resistance_25c_ohm : 0.0,
        p ? p->resistance_temp_coeff_per_k : 0.0,
        p ? p->max_discharge_current_a : 0.0, p ? p->max_charge_current_a : 0.0,
        p ? p->max_discharge_power_w : 0.0, p ? p->max_charge_power_w : 0.0,
        p ? p->thermal_capacity_j_per_k : 0.0, p ? p->cooling_ua_w_per_k : 0.0,
        p ? p->initial_temperature_c : 0.0, p ? p->ambient_temperature_c : 0.0,
        p ? p->initial_soc_0_1 : 0.0, p ? p->min_soc_0_1 : 0.0,
        p ? p->max_soc_0_1 : 0.0, p ? p->thermal_derate_start_c : 0.0,
        p ? p->thermal_safe_c : 0.0, p ? p->auxiliary_power_w : 0.0,
        p ? p->front_peak_power_w : 0.0, p ? p->front_continuous_power_w : 0.0,
        p ? p->front_peak_torque_nm : 0.0, p ? p->front_regen_torque_nm : 0.0,
        p ? p->front_max_speed_radps : 0.0, p ? p->front_gear_ratio : 0.0,
        p ? p->front_gear_efficiency : 0.0, p ? p->front_motor_efficiency : 0.0,
        p ? p->front_regen_efficiency : 0.0,
        p ? p->rear_peak_power_w : 0.0, p ? p->rear_continuous_power_w : 0.0,
        p ? p->rear_peak_torque_nm : 0.0, p ? p->rear_regen_torque_nm : 0.0,
        p ? p->rear_max_speed_radps : 0.0, p ? p->rear_gear_ratio : 0.0,
        p ? p->rear_gear_efficiency : 0.0, p ? p->rear_motor_efficiency : 0.0,
        p ? p->rear_regen_efficiency : 0.0,
        p ? p->front_brake_max_nm : 0.0, p ? p->rear_brake_max_nm : 0.0,
        p ? p->front_brake_bias : 0.0, p ? p->brake_actuator_tau_s : 0.0,
        p ? p->brake_torque_slew_nmps : 0.0
    };
    if (p == NULL || !isfinite(values[0])) return 0;
    {
        size_t i;
        for (i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
            if (!isfinite(values[i])) return 0;
    }
    if (!(p->pack_nominal_voltage_v >= 100.0 && p->pack_nominal_voltage_v <= 1500.0 &&
          p->ocv_0_v >= 100.0 && p->ocv_100_v <= 1500.0 &&
          p->capacity_ah > 0.0 && p->capacity_ah <= 2000.0 &&
          p->resistance_25c_ohm >= 0.001 && p->resistance_25c_ohm <= 0.5 &&
          p->resistance_temp_coeff_per_k >= 0.0 && p->resistance_temp_coeff_per_k <= 0.05 &&
          p->max_discharge_current_a > 0.0 && p->max_discharge_current_a <= 5000.0 &&
          p->max_charge_current_a > 0.0 && p->max_charge_current_a <= 5000.0 &&
          p->max_discharge_power_w > 0.0 && p->max_discharge_power_w <= 1.0e7 &&
          p->max_charge_power_w > 0.0 && p->max_charge_power_w <= 1.0e7 &&
          p->thermal_capacity_j_per_k > 0.0 && p->thermal_capacity_j_per_k <= 1.0e8 &&
          p->cooling_ua_w_per_k >= 0.0 && p->cooling_ua_w_per_k <= 1.0e6 &&
          p->initial_temperature_c >= -80.0 && p->initial_temperature_c <= 150.0 &&
          p->ambient_temperature_c >= -80.0 && p->ambient_temperature_c <= 100.0 &&
          p->initial_soc_0_1 >= 0.0 && p->initial_soc_0_1 <= 1.0 &&
          p->thermal_derate_start_c >= -40.0 && p->thermal_safe_c <= 150.0 &&
          p->auxiliary_power_w >= 0.0 && p->auxiliary_power_w <= 100000.0)) return 0;
    if (!(p->pack_nominal_voltage_v > 0.0 && p->ocv_0_v > 0.0 &&
          p->ocv_50_v > p->ocv_0_v && p->ocv_100_v > p->ocv_50_v &&
          p->capacity_ah > 0.0 && p->resistance_25c_ohm > 0.0 &&
          p->resistance_temp_coeff_per_k >= 0.0 &&
          p->max_discharge_current_a > 0.0 && p->max_charge_current_a > 0.0 &&
          p->max_discharge_power_w > 0.0 && p->max_charge_power_w > 0.0 &&
          p->thermal_capacity_j_per_k > 0.0 && p->cooling_ua_w_per_k >= 0.0 &&
          p->max_soc_0_1 > p->min_soc_0_1 && p->min_soc_0_1 >= 0.0 &&
          p->max_soc_0_1 <= 1.0 && p->initial_soc_0_1 >= p->min_soc_0_1 &&
          p->initial_soc_0_1 <= p->max_soc_0_1 && p->thermal_safe_c > p->thermal_derate_start_c &&
          p->auxiliary_power_w >= 0.0 &&
          p->front_peak_power_w > 0.0 && p->front_continuous_power_w > 0.0 &&
          p->front_peak_torque_nm > 0.0 && p->front_regen_torque_nm > 0.0 &&
          p->front_max_speed_radps > 0.0 && p->front_gear_ratio > 0.0 &&
          p->front_gear_efficiency > 0.0 && p->front_gear_efficiency <= 1.0 &&
          p->front_motor_efficiency > 0.0 && p->front_motor_efficiency <= 1.0 &&
          p->front_regen_efficiency > 0.0 && p->front_regen_efficiency <= 1.0 &&
          p->rear_peak_power_w > 0.0 && p->rear_continuous_power_w > 0.0 &&
          p->rear_peak_torque_nm > 0.0 && p->rear_regen_torque_nm > 0.0 &&
          p->rear_max_speed_radps > 0.0 && p->rear_gear_ratio > 0.0 &&
          p->rear_gear_efficiency > 0.0 && p->rear_gear_efficiency <= 1.0 &&
          p->rear_motor_efficiency > 0.0 && p->rear_motor_efficiency <= 1.0 &&
          p->rear_regen_efficiency > 0.0 && p->rear_regen_efficiency <= 1.0 &&
          p->front_brake_max_nm > 0.0 && p->rear_brake_max_nm > 0.0 &&
          p->front_brake_bias > 0.0 && p->front_brake_bias < 1.0 &&
          p->brake_actuator_tau_s > 0.0 && p->brake_actuator_tau_s <= 10.0 &&
          p->brake_torque_slew_nmps > 0.0 && p->brake_torque_slew_nmps <= 1.0e7 &&
          p->front_peak_power_w <= 1.0e7 && p->front_continuous_power_w <= p->front_peak_power_w &&
          p->front_peak_torque_nm <= 1.0e6 && p->front_regen_torque_nm <= 1.0e6 &&
          p->front_max_speed_radps <= 1.0e5 && p->front_gear_ratio <= 100.0 &&
          p->rear_peak_power_w <= 1.0e7 && p->rear_continuous_power_w <= p->rear_peak_power_w &&
          p->rear_peak_torque_nm <= 1.0e6 && p->rear_regen_torque_nm <= 1.0e6 &&
          p->rear_max_speed_radps <= 1.0e5 && p->rear_gear_ratio <= 100.0 &&
          p->front_brake_max_nm <= 1.0e6 && p->rear_brake_max_nm <= 1.0e6)) return 0;
    return 1;
}

double ev14_powertrain_ocv_from_soc(const ev14_powertrain_params_t *p, double soc)
{
    double s;
    if (p == NULL || !isfinite(soc)) return 0.0;
    s = clampd(soc, 0.0, 1.0);
    if (s <= 0.5) return p->ocv_0_v + (p->ocv_50_v - p->ocv_0_v) * (s / 0.5);
    return p->ocv_50_v + (p->ocv_100_v - p->ocv_50_v) * ((s - 0.5) / 0.5);
}

double ev14_powertrain_resistance(const ev14_powertrain_params_t *p, double temp_c)
{
    if (p == NULL || !isfinite(temp_c)) return 0.0;
    return p->resistance_25c_ohm * (1.0 + p->resistance_temp_coeff_per_k * (temp_c - 25.0));
}

int ev14_powertrain_solve_terminal_power(double power_w, double ocv_v, double r_ohm,
                                         double *current_out, double *voltage_out)
{
    double disc, root, current, voltage;
    if (current_out == NULL || voltage_out == NULL || !isfinite(power_w) ||
        !isfinite(ocv_v) || !isfinite(r_ohm) || ocv_v <= 0.0 || r_ohm <= 0.0) return -1;
    disc = ocv_v * ocv_v - 4.0 * r_ohm * power_w;
    if (disc < 0.0) return -2;
    root = sqrt(disc);
    current = (fabs(power_w) < EV14_PT_EPS) ? 0.0 : (2.0 * power_w) / (ocv_v + root);
    voltage = ocv_v - current * r_ohm;
    if (!isfinite(current) || !isfinite(voltage) || voltage <= 0.0) return -3;
    *current_out = current;
    *voltage_out = voltage;
    return 0;
}

static double motor_torque_local_limit(double request, double speed,
                                       double max_drive, double max_regen,
                                       double max_power, double max_speed,
                                       uint32_t *flags)
{
    double lim;
    if (!isfinite(request) || !isfinite(speed)) return 0.0;
    if (fabs(speed) >= max_speed) {
        if (flags != NULL && fabs(request) > EV14_PT_EPS) *flags |= EV14_PT_LIMIT_MOTOR_SPEED;
        return 0.0;
    }
    if (request >= 0.0) {
        lim = max_drive;
        if (fabs(speed) > 1.0) {
            double p_lim = max_power / fabs(speed);
            if (p_lim < lim) {
                lim = p_lim;
                if (flags != NULL) *flags |= EV14_PT_LIMIT_MOTOR_POWER;
            }
        }
        if (request > lim + 1.0e-8 && flags != NULL) *flags |= EV14_PT_LIMIT_MOTOR_TORQUE;
        return clampd(request, 0.0, lim);
    }
    if (-request > max_regen + 1.0e-8 && flags != NULL) *flags |= EV14_PT_LIMIT_MOTOR_TORQUE;
    return -clampd(-request, 0.0, max_regen);
}

static double dc_power_for_motor(double torque, double speed, double eta_drive, double eta_regen)
{
    double mech = torque * speed;
    return (mech >= 0.0) ? (mech / eta_drive) : (mech * eta_regen);
}

int ev14_powertrain_step(const ev14_powertrain_params_t *p,
                         ev14_powertrain_state_t *s,
                         double dt,
                         double accelerator,
                         double brake,
                         double front_speed,
                         double rear_speed,
                         ev14_powertrain_output_t *o)
{
    double ocv, resistance, thermal_scale, discharge_soc_scale, charge_soc_scale;
    double p_discharge, p_charge, max_by_current, max_charge_by_current;
    double req_front, req_rear, front, rear, dc_motor, dc_total, scale;
    double brake_total_wheel_nm = 0.0, front_regen_wheel_max, rear_regen_wheel_max;
    double front_regen_wheel, rear_regen_wheel, regen_total, friction_remaining;
    double current, voltage, loss, front_mech, rear_mech;
    double front_brake_total, rear_brake_total;
    int i;

    if (!ev14_powertrain_params_validate(p) || s == NULL || o == NULL ||
        !isfinite(s->soc_0_1) || s->soc_0_1 < p->min_soc_0_1 || s->soc_0_1 > p->max_soc_0_1 ||
        !isfinite(s->battery_temperature_c) || s->battery_temperature_c < -80.0 || s->battery_temperature_c > 150.0 ||
        !isfinite(s->previous_brake_torque_nm[0]) || !isfinite(s->previous_brake_torque_nm[1]) ||
        !isfinite(s->previous_brake_torque_nm[2]) || !isfinite(s->previous_brake_torque_nm[3]) ||
        s->previous_brake_torque_nm[0] < 0.0 || s->previous_brake_torque_nm[0] > p->front_brake_max_nm ||
        s->previous_brake_torque_nm[1] < 0.0 || s->previous_brake_torque_nm[1] > p->front_brake_max_nm ||
        s->previous_brake_torque_nm[2] < 0.0 || s->previous_brake_torque_nm[2] > p->rear_brake_max_nm ||
        s->previous_brake_torque_nm[3] < 0.0 || s->previous_brake_torque_nm[3] > p->rear_brake_max_nm ||
        !isfinite(dt) || dt <= 0.0 || dt > 0.1 ||
        !isfinite(accelerator) || accelerator < 0.0 || accelerator > 1.0 ||
        !isfinite(brake) || brake < 0.0 || brake > 1.0 ||
        !isfinite(front_speed) || !isfinite(rear_speed)) return -1;

    memset(o, 0, sizeof(*o));
    ocv = ev14_powertrain_ocv_from_soc(p, s->soc_0_1);
    resistance = ev14_powertrain_resistance(p, s->battery_temperature_c);
    if (!(ocv > 0.0 && resistance > 0.0)) return -2;

    thermal_scale = 1.0;
    if (s->battery_temperature_c >= p->thermal_safe_c) thermal_scale = 0.0;
    else if (s->battery_temperature_c > p->thermal_derate_start_c) {
        thermal_scale = (p->thermal_safe_c - s->battery_temperature_c) /
                        (p->thermal_safe_c - p->thermal_derate_start_c);
        o->limit_flags |= EV14_PT_LIMIT_THERMAL;
    }
    discharge_soc_scale = 1.0;
    if (s->soc_0_1 <= p->min_soc_0_1) discharge_soc_scale = 0.0;
    else if (s->soc_0_1 < 0.15) {
        discharge_soc_scale = (s->soc_0_1 - p->min_soc_0_1) / (0.15 - p->min_soc_0_1);
        o->limit_flags |= EV14_PT_LIMIT_SOC;
    }
    charge_soc_scale = 1.0;
    if (s->soc_0_1 >= p->max_soc_0_1) charge_soc_scale = 0.0;
    else if (s->soc_0_1 > 0.90) {
        charge_soc_scale = (p->max_soc_0_1 - s->soc_0_1) / (p->max_soc_0_1 - 0.90);
        o->limit_flags |= EV14_PT_LIMIT_SOC;
    }

    max_by_current = p->max_discharge_current_a *
                     (ocv - p->max_discharge_current_a * resistance);
    max_charge_by_current = p->max_charge_current_a *
                            (ocv + p->max_charge_current_a * resistance);
    p_discharge = min2(p->max_discharge_power_w, max_by_current) * thermal_scale * discharge_soc_scale;
    p_charge = min2(p->max_charge_power_w, max_charge_by_current) * thermal_scale * charge_soc_scale;
    if (p_discharge < 0.0) p_discharge = 0.0;
    if (p_charge < 0.0) p_charge = 0.0;

    /* Brake request: allocate motor regeneration first, then friction brakes. */
    if (brake > 0.0) {
        brake_total_wheel_nm = brake * (2.0 * p->front_brake_max_nm + 2.0 * p->rear_brake_max_nm);
        front_regen_wheel_max = p->front_regen_torque_nm * p->front_gear_ratio * p->front_gear_efficiency;
        rear_regen_wheel_max = p->rear_regen_torque_nm * p->rear_gear_ratio * p->rear_gear_efficiency;
        regen_total = min2(brake_total_wheel_nm, front_regen_wheel_max + rear_regen_wheel_max);
        front_regen_wheel = (front_regen_wheel_max + rear_regen_wheel_max > 0.0) ?
            regen_total * front_regen_wheel_max / (front_regen_wheel_max + rear_regen_wheel_max) : 0.0;
        rear_regen_wheel = regen_total - front_regen_wheel;
        req_front = -front_regen_wheel / (p->front_gear_ratio * p->front_gear_efficiency);
        req_rear = -rear_regen_wheel / (p->rear_gear_ratio * p->rear_gear_efficiency);
        o->requested_front_motor_torque_nm = req_front;
        o->requested_rear_motor_torque_nm = req_rear;
    } else {
        req_front = accelerator * (p->front_peak_torque_nm + p->rear_peak_torque_nm) *
                    p->front_peak_torque_nm / (p->front_peak_torque_nm + p->rear_peak_torque_nm);
        req_rear = accelerator * (p->front_peak_torque_nm + p->rear_peak_torque_nm) - req_front;
        o->requested_front_motor_torque_nm = req_front;
        o->requested_rear_motor_torque_nm = req_rear;
    }

    front = motor_torque_local_limit(req_front, front_speed, p->front_peak_torque_nm,
                                     p->front_regen_torque_nm, p->front_peak_power_w,
                                     p->front_max_speed_radps, &o->limit_flags);
    rear = motor_torque_local_limit(req_rear, rear_speed, p->rear_peak_torque_nm,
                                    p->rear_regen_torque_nm, p->rear_peak_power_w,
                                    p->rear_max_speed_radps, &o->limit_flags);

    dc_motor = dc_power_for_motor(front, front_speed, p->front_motor_efficiency, p->front_regen_efficiency) +
               dc_power_for_motor(rear, rear_speed, p->rear_motor_efficiency, p->rear_regen_efficiency);
    dc_total = dc_motor + p->auxiliary_power_w;
    if (dc_total > p_discharge) {
        double available_motor_dc = p_discharge - p->auxiliary_power_w;
        scale = (dc_motor > EV14_PT_EPS) ? clampd(available_motor_dc / dc_motor, 0.0, 1.0) : 0.0;
        front *= scale;
        rear *= scale;
        o->limit_flags |= EV14_PT_LIMIT_PACK_DISCHARGE;
        dc_motor = dc_power_for_motor(front, front_speed, p->front_motor_efficiency, p->front_regen_efficiency) +
                   dc_power_for_motor(rear, rear_speed, p->rear_motor_efficiency, p->rear_regen_efficiency);
        dc_total = dc_motor + p->auxiliary_power_w;
    } else if (dc_total < -p_charge) {
        double allowed_regen_dc = p_charge + p->auxiliary_power_w;
        scale = (dc_motor < -EV14_PT_EPS) ? clampd(allowed_regen_dc / (-dc_motor), 0.0, 1.0) : 0.0;
        front *= scale;
        rear *= scale;
        o->limit_flags |= EV14_PT_LIMIT_PACK_CHARGE;
        dc_motor = dc_power_for_motor(front, front_speed, p->front_motor_efficiency, p->front_regen_efficiency) +
                   dc_power_for_motor(rear, rear_speed, p->rear_motor_efficiency, p->rear_regen_efficiency);
        dc_total = dc_motor + p->auxiliary_power_w;
    }

    front_mech = front * front_speed;
    rear_mech = rear * rear_speed;
    if (ev14_powertrain_solve_terminal_power(dc_total, ocv, resistance, &current, &voltage) != 0) {
        return -3;
    }
    if (current > p->max_discharge_current_a + 1.0e-6) o->limit_flags |= EV14_PT_LIMIT_CURRENT;
    if (current < -p->max_charge_current_a - 1.0e-6) o->limit_flags |= EV14_PT_LIMIT_CURRENT;
    if (fabs(current) > p->max_discharge_current_a + 1.0e-6 ||
        current < -p->max_charge_current_a - 1.0e-6) return -4;

    loss = current * current * resistance;
    s->soc_0_1 -= current * dt / (p->capacity_ah * 3600.0);
    s->soc_0_1 = clampd(s->soc_0_1, p->min_soc_0_1, p->max_soc_0_1);
    s->battery_temperature_c += (loss - p->cooling_ua_w_per_k *
        (s->battery_temperature_c - p->ambient_temperature_c)) * dt / p->thermal_capacity_j_per_k;

    /* Actual regenerative wheel torque after pack-level charge limiting. */
    o->actual_regen_wheel_torque_nm =
        (-front * p->front_gear_ratio * p->front_gear_efficiency) +
        (-rear * p->rear_gear_ratio * p->rear_gear_efficiency);
    if (o->actual_regen_wheel_torque_nm < 0.0) o->actual_regen_wheel_torque_nm = 0.0;
    friction_remaining = brake_total_wheel_nm - o->actual_regen_wheel_torque_nm;
    if (friction_remaining < 0.0) friction_remaining = 0.0;
    front_brake_total = friction_remaining * p->front_brake_bias;
    rear_brake_total = friction_remaining * (1.0 - p->front_brake_bias);
    {
        double alpha = dt / (p->brake_actuator_tau_s + dt);
        for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
            double desired = 0.0;
            double maximum = (i < 2) ? p->front_brake_max_nm : p->rear_brake_max_nm;
            double filtered, max_delta;
            if (brake > 0.0) desired = (i < 2) ? (front_brake_total * 0.5) : (rear_brake_total * 0.5);
            desired = min2(desired, maximum);
            filtered = s->previous_brake_torque_nm[i] +
                       alpha * (desired - s->previous_brake_torque_nm[i]);
            max_delta = p->brake_torque_slew_nmps * dt;
            filtered = clampd(filtered,
                s->previous_brake_torque_nm[i] - max_delta,
                s->previous_brake_torque_nm[i] + max_delta);
            filtered = clampd(filtered, 0.0, maximum);
            o->front_friction_brake_torque_nm[i] = filtered;
            s->previous_brake_torque_nm[i] = filtered;
        }
        if (front_brake_total * 0.5 > p->front_brake_max_nm ||
            rear_brake_total * 0.5 > p->rear_brake_max_nm) o->limit_flags |= EV14_PT_LIMIT_BRAKE_CAP;
    }

    o->applied_front_motor_torque_nm = front;
    o->applied_rear_motor_torque_nm = rear;
    o->front_motor_speed_radps = front_speed;
    o->rear_motor_speed_radps = rear_speed;
    o->front_motor_mechanical_power_w = front_mech;
    o->rear_motor_mechanical_power_w = rear_mech;
    o->battery_ocv_v = ocv;
    o->battery_voltage_v = voltage;
    o->battery_current_a = current;
    o->battery_terminal_power_w = voltage * current;
    o->battery_internal_loss_w = loss;
    o->battery_resistance_ohm = resistance;
    o->battery_discharge_limit_w = p_discharge;
    o->battery_charge_limit_w = p_charge;
    o->battery_temperature_c = s->battery_temperature_c;
    o->battery_soc_0_1 = s->soc_0_1;
    return 0;
}
