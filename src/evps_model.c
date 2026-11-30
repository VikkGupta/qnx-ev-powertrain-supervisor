#include <math.h>
#include <stdint.h>

#include "evps_model.h"

static int finite_float(float value)
{
    return (value == value) &&
           (value <= 3.402823466e+38F) &&
           (value >= -3.402823466e+38F);
}

float evps_battery_ocv_from_soc(float soc_0_1)
{
    float soc = soc_0_1;

    if (!finite_float(soc)) {
        return EVPS_BATTERY_OCV_EMPTY_V;
    }
    if (soc < 0.0f) soc = 0.0f;
    if (soc > 1.0f) soc = 1.0f;

    return EVPS_BATTERY_OCV_EMPTY_V +
           ((EVPS_BATTERY_OCV_FULL_V - EVPS_BATTERY_OCV_EMPTY_V) * soc);
}

float evps_battery_resistance_from_temperature(float temperature_c)
{
    float resistance_ohm;

    if (!finite_float(temperature_c)) {
        return EVPS_BATTERY_R0_AT_25C_OHM;
    }

    resistance_ohm = EVPS_BATTERY_R0_AT_25C_OHM *
        (1.0f + EVPS_BATTERY_R_TEMP_COEFF_PER_C *
         (temperature_c - EVPS_BATTERY_AMBIENT_TEMP_C));

    /* Avoid an unphysical zero/negative resistance outside the nominal range. */
    if (resistance_ohm < 0.02f) resistance_ohm = 0.02f;
    return resistance_ohm;
}

float evps_motor_mechanical_power_w(float torque_nm, float motor_speed_rad_s)
{
    if (!finite_float(torque_nm) || !finite_float(motor_speed_rad_s) ||
        torque_nm < 0.0f || motor_speed_rad_s < 0.0f) {
        return 0.0f;
    }
    return torque_nm * motor_speed_rad_s;
}

float evps_battery_terminal_power_from_motor_power(float motor_mechanical_power_w)
{
    if (!finite_float(motor_mechanical_power_w) || motor_mechanical_power_w < 0.0f) {
        return 0.0f;
    }
    return motor_mechanical_power_w / EVPS_MOTOR_INVERTER_EFFICIENCY;
}

float evps_motor_torque_limit_from_battery_power(float battery_terminal_power_limit_w,
                                                  float motor_speed_rad_s)
{
    float effective_speed;
    float torque_limit_nm;

    if (!finite_float(battery_terminal_power_limit_w) ||
        !finite_float(motor_speed_rad_s) ||
        battery_terminal_power_limit_w <= 0.0f || motor_speed_rad_s < 0.0f) {
        return 0.0f;
    }

    effective_speed = motor_speed_rad_s;
    if (effective_speed < EVPS_MIN_SPEED_FOR_POWER_LIMIT_RAD_S) {
        effective_speed = EVPS_MIN_SPEED_FOR_POWER_LIMIT_RAD_S;
    }

    /* Pbattery = Pmotor / eta; Tlimit = Pbattery_limit * eta / omega. */
    torque_limit_nm = (battery_terminal_power_limit_w *
                       EVPS_MOTOR_INVERTER_EFFICIENCY) / effective_speed;
    if (torque_limit_nm > EVPS_MAX_MOTOR_TORQUE_NM) {
        torque_limit_nm = EVPS_MAX_MOTOR_TORQUE_NM;
    }
    if (torque_limit_nm < 0.0f) torque_limit_nm = 0.0f;
    return torque_limit_nm;
}

int evps_battery_solve_terminal_power(float terminal_power_w,
                                      float open_circuit_voltage_v,
                                      float resistance_ohm,
                                      float *current_a_out,
                                      float *terminal_voltage_v_out)
{
    double ocv;
    double resistance;
    double power;
    double discriminant;
    double root;
    double current;
    double terminal_voltage;

    if (current_a_out == 0 || terminal_voltage_v_out == 0 ||
        !finite_float(terminal_power_w) ||
        !finite_float(open_circuit_voltage_v) ||
        !finite_float(resistance_ohm) ||
        terminal_power_w < 0.0f || open_circuit_voltage_v <= 0.0f ||
        resistance_ohm < 0.0f) {
        return -1;
    }

    if (terminal_power_w == 0.0f) {
        *current_a_out = 0.0f;
        *terminal_voltage_v_out = open_circuit_voltage_v;
        return 0;
    }

    ocv = (double)open_circuit_voltage_v;
    resistance = (double)resistance_ohm;
    power = (double)terminal_power_w;
    discriminant = (ocv * ocv) - (4.0 * resistance * power);

    if (discriminant < 0.0) {
        return -1; /* Requested terminal power exceeds the Thevenin maximum. */
    }

    root = sqrt(discriminant);
    /* Numerically stable form of (OCV - sqrt(discriminant)) / (2*R). */
    current = (2.0 * power) / (ocv + root);
    terminal_voltage = ocv - (current * resistance);

    if (current < 0.0 || terminal_voltage <= 0.0 ||
        current > 10000.0 || terminal_voltage > ocv) {
        return -1;
    }

    *current_a_out = (float)current;
    *terminal_voltage_v_out = (float)terminal_voltage;
    return 0;
}

int evps_battery_thermal_step(float previous_temperature_c,
                              float current_a,
                              float resistance_ohm,
                              float dt_s,
                              float *next_temperature_c_out)
{
    double heat_generation_w;
    double cooling_w;
    double temperature_rate_c_per_s;
    double next_temperature_c;

    if (next_temperature_c_out == 0 ||
        !finite_float(previous_temperature_c) ||
        !finite_float(current_a) || !finite_float(resistance_ohm) ||
        !finite_float(dt_s) || current_a < 0.0f ||
        resistance_ohm < 0.0f || dt_s <= 0.0f || dt_s > 0.1f) {
        return -1;
    }

    heat_generation_w = (double)current_a * (double)current_a *
                        (double)resistance_ohm;
    cooling_w = (double)EVPS_BATTERY_COOLING_W_PER_K *
                ((double)previous_temperature_c -
                 (double)EVPS_BATTERY_AMBIENT_TEMP_C);
    temperature_rate_c_per_s =
        (heat_generation_w - cooling_w) /
        (double)EVPS_BATTERY_THERMAL_CAPACITY_J_PER_K;
    next_temperature_c = (double)previous_temperature_c +
                         (temperature_rate_c_per_s * (double)dt_s);

    if (next_temperature_c < -40.0 || next_temperature_c > 200.0) {
        return -1;
    }

    *next_temperature_c_out = (float)next_temperature_c;
    return 0;
}
