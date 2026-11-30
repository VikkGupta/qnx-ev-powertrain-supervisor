#include <math.h>
#include <stdio.h>

#include "evps_model.h"

static int tests_run = 0;
static int tests_failed = 0;

static void check_true(const char *name, int condition)
{
    ++tests_run;
    if (condition) {
        printf("[PASS] %s\n", name);
    } else {
        printf("[FAIL] %s\n", name);
        ++tests_failed;
    }
}

static int near_float(float actual, float expected, float tolerance)
{
    return fabs((double)actual - (double)expected) <= (double)tolerance;
}

int main(void)
{
    float current_a = -1.0f;
    float voltage_v = -1.0f;
    float next_temperature_c = 0.0f;
    float ocv_v;
    float resistance_ohm;
    float motor_power_w;
    float battery_power_w;
    float torque_limit_nm;
    int status;

    check_true("OCV at empty SOC is 330 V",
               near_float(evps_battery_ocv_from_soc(0.0f), 330.0f, 0.001f));
    check_true("OCV at 80% SOC is 370 V",
               near_float(evps_battery_ocv_from_soc(0.80f), 370.0f, 0.001f));
    check_true("OCV at full SOC is 380 V",
               near_float(evps_battery_ocv_from_soc(1.0f), 380.0f, 0.001f));

    check_true("R0 at 25 C is 55 mOhm",
               near_float(evps_battery_resistance_from_temperature(25.0f),
                          0.055f, 0.00001f));
    check_true("R0 increases with temperature",
               evps_battery_resistance_from_temperature(50.0f) >
               evps_battery_resistance_from_temperature(25.0f));

    motor_power_w = evps_motor_mechanical_power_w(42.4f, 1349.4f);
    battery_power_w = evps_battery_terminal_power_from_motor_power(motor_power_w);
    check_true("motor/inverter efficiency is applied once",
               near_float(battery_power_w * EVPS_MOTOR_INVERTER_EFFICIENCY,
                          motor_power_w, 0.1f));

    torque_limit_nm = evps_motor_torque_limit_from_battery_power(
        EVPS_MAX_BATTERY_POWER_W, 1349.4f);
    check_true("65 kW terminal limit produces about 42.4 Nm at 1349.4 rad/s",
               near_float(torque_limit_nm, 42.4f, 0.15f));
    check_true("low-speed torque remains capped by motor maximum",
               near_float(evps_motor_torque_limit_from_battery_power(
                              EVPS_MAX_BATTERY_POWER_W, 0.0f),
                          EVPS_MAX_MOTOR_TORQUE_NM, 0.001f));

    ocv_v = evps_battery_ocv_from_soc(0.80f);
    resistance_ohm = evps_battery_resistance_from_temperature(30.0f);
    status = evps_battery_solve_terminal_power(65000.0f, ocv_v,
                                               resistance_ohm,
                                               &current_a, &voltage_v);
    check_true("Thevenin solver accepts feasible 65 kW load", status == 0);
    check_true("Thevenin terminal voltage is below OCV and positive",
               voltage_v > 0.0f && voltage_v < ocv_v);
    check_true("Thevenin current is positive for discharge", current_a > 0.0f);
    check_true("terminal voltage multiplied by current recovers requested power",
               near_float(voltage_v * current_a, 65000.0f, 1.0f));

    current_a = -1.0f;
    voltage_v = -1.0f;
    status = evps_battery_solve_terminal_power(0.0f, ocv_v,
                                               resistance_ohm,
                                               &current_a, &voltage_v);
    check_true("zero-power solution succeeds", status == 0);
    check_true("zero-power solution gives zero current", near_float(current_a, 0.0f, 0.0001f));
    check_true("zero-power solution gives OCV terminal voltage",
               near_float(voltage_v, ocv_v, 0.0001f));

    status = evps_battery_solve_terminal_power(
        (ocv_v * ocv_v / (4.0f * resistance_ohm)) + 1.0f,
        ocv_v, resistance_ohm, &current_a, &voltage_v);
    check_true("Thevenin solver rejects power above maximum transferable power",
               status != 0);

    status = evps_battery_thermal_step(25.0f, 180.0f, 0.055f,
                                       0.01f, &next_temperature_c);
    check_true("thermal step succeeds for valid input", status == 0);
    check_true("I-squared-R heating raises temperature above ambient",
               next_temperature_c > 25.0f);
    check_true("full-pack thermal capacity keeps one-step rise small",
               (next_temperature_c - 25.0f) < 0.001f);

    status = evps_battery_thermal_step(30.0f, 0.0f, 0.055f,
                                       0.01f, &next_temperature_c);
    check_true("thermal model cools toward ambient without current",
               status == 0 && next_temperature_c < 30.0f);
    check_true("thermal step rejects dt above 100 ms",
               evps_battery_thermal_step(25.0f, 1.0f, 0.055f,
                                         0.2f, &next_temperature_c) != 0);

    printf("\nTests run: %d, passed: %d, failed: %d\n",
           tests_run, tests_run - tests_failed, tests_failed);
    return (tests_failed == 0) ? 0 : 1;
}
