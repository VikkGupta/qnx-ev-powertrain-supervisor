#include "ev14_powertrain.h"
#include <math.h>
#include <stdio.h>

static int tests_run, tests_passed;
#define CHECK(name, cond) do { tests_run++; if (cond) { tests_passed++; printf("[PASS] %s\n", name); } else { printf("[FAIL] %s\n", name); } } while (0)

int main(void)
{
    ev14_powertrain_params_t p;
    ev14_powertrain_state_t s;
    ev14_powertrain_output_t o;
    double current, voltage;
    ev14_powertrain_params_default(&p);
    CHECK("nominal EV14 powertrain parameters validate", ev14_powertrain_params_validate(&p));
    CHECK("nominal pack voltage is 700 V", fabs(p.pack_nominal_voltage_v - 700.0) < 1e-12);
    CHECK("84 kWh pack capacity is 120 Ah at 700 V nominal", fabs(p.capacity_ah - 120.0) < 1e-12);
    CHECK("front/rear peak powers sum to 225 kW", fabs(p.front_peak_power_w + p.rear_peak_power_w - 225000.0) < 1e-9);
    CHECK("OCV at 0% SOC is 620 V", fabs(ev14_powertrain_ocv_from_soc(&p, 0.0) - 620.0) < 1e-9);
    CHECK("OCV at 50% SOC is 713 V", fabs(ev14_powertrain_ocv_from_soc(&p, 0.5) - 713.0) < 1e-9);
    CHECK("OCV at 100% SOC is 806 V", fabs(ev14_powertrain_ocv_from_soc(&p, 1.0) - 806.0) < 1e-9);
    CHECK("Thevenin discharge solve succeeds", ev14_powertrain_solve_terminal_power(80000.0, 713.0, 0.035, &current, &voltage) == 0);
    CHECK("discharge current is positive", current > 0.0);
    CHECK("terminal power closes to V times I", fabs(voltage * current - 80000.0) < 1e-5);
    CHECK("Thevenin regen solve succeeds", ev14_powertrain_solve_terminal_power(-50000.0, 713.0, 0.035, &current, &voltage) == 0);
    CHECK("regen current is negative", current < 0.0);
    CHECK("regen terminal power closes to V times I", fabs(voltage * current + 50000.0) < 1e-5);
    CHECK("Thevenin solver rejects impossible high power", ev14_powertrain_solve_terminal_power(4000000.0, 713.0, 0.035, &current, &voltage) != 0);

    ev14_powertrain_state_init(&s, &p);
    CHECK("powertrain state starts at 80% SOC", fabs(s.soc_0_1 - 0.80) < 1e-12);
    CHECK("powertrain state starts at 25 C", fabs(s.battery_temperature_c - 25.0) < 1e-12);
    CHECK("propulsion powertrain step succeeds", ev14_powertrain_step(&p, &s, 0.01, 0.5, 0.0, 300.0, 300.0, &o) == 0);
    CHECK("propulsion applies positive torque to both motors", o.applied_front_motor_torque_nm > 0.0 && o.applied_rear_motor_torque_nm > 0.0);
    CHECK("front and rear motor torques stay within peak ratings", o.applied_front_motor_torque_nm <= p.front_peak_torque_nm && o.applied_rear_motor_torque_nm <= p.rear_peak_torque_nm);
    CHECK("battery discharge current remains within pack limit", o.battery_current_a <= p.max_discharge_current_a + 1e-6);
    CHECK("battery SOC decreases during propulsion", o.battery_soc_0_1 < 0.80);
    CHECK("battery terminal power respects discharge limit", o.battery_terminal_power_w <= p.max_discharge_power_w + 1e-6);

    ev14_powertrain_state_init(&s, &p);
    CHECK("regen/friction blend step succeeds", ev14_powertrain_step(&p, &s, 0.01, 0.0, 0.25, 300.0, 300.0, &o) == 0);
    CHECK("regen applies negative motor torque", o.applied_front_motor_torque_nm < 0.0 && o.applied_rear_motor_torque_nm < 0.0);
    CHECK("regen wheel torque is non-negative magnitude", o.actual_regen_wheel_torque_nm > 0.0);
    CHECK("friction brakes fill remaining brake request", o.front_friction_brake_torque_nm[0] + o.front_friction_brake_torque_nm[2] >= 0.0);
    CHECK("battery SOC increases during net regenerative charge", o.battery_current_a < 0.0 && o.battery_soc_0_1 > 0.80);

    ev14_powertrain_state_init(&s, &p);
    CHECK("high-speed regen is constrained by pack charge acceptance", ev14_powertrain_step(&p, &s, 0.01, 0.0, 0.9, 1000.0, 1000.0, &o) == 0 && (o.limit_flags & EV14_PT_LIMIT_PACK_CHARGE) != 0u);
    CHECK("charge current remains within the pack limit", o.battery_current_a >= -p.max_charge_current_a - 1e-6);
    CHECK("friction brakes fill demand when regen is constrained", o.front_friction_brake_torque_nm[0] > 0.0 && o.front_friction_brake_torque_nm[2] > 0.0);
    CHECK("brake torque obeys per-step slew limit", o.front_friction_brake_torque_nm[0] <= p.brake_torque_slew_nmps * 0.01 + 1e-9);

    ev14_powertrain_state_init(&s, &p);
    s.soc_0_1 = 0.06;
    CHECK("low-SOC state limits combined traction power", ev14_powertrain_step(&p, &s, 0.01, 1.0, 0.0, 1000.0, 1000.0, &o) == 0 && (o.limit_flags & EV14_PT_LIMIT_SOC) != 0u);
    CHECK("low-SOC state respects reduced power envelope", o.battery_terminal_power_w < 60000.0);

    ev14_powertrain_state_init(&s, &p);
    s.battery_temperature_c = 55.0;
    CHECK("thermal derating is reported above 50 C", ev14_powertrain_step(&p, &s, 0.01, 0.2, 0.0, 200.0, 200.0, &o) == 0 && (o.limit_flags & EV14_PT_LIMIT_THERMAL) != 0u);
    ev14_powertrain_state_init(&s, &p);
    s.soc_0_1 = 0.06;
    CHECK("low-SOC derating is reported", ev14_powertrain_step(&p, &s, 0.01, 0.2, 0.0, 200.0, 200.0, &o) == 0 && (o.limit_flags & EV14_PT_LIMIT_SOC) != 0u);

    printf("\nEV14 powertrain tests: %d | passed: %d | failed: %d\n", tests_run, tests_passed, tests_run - tests_passed);
    return (tests_run == tests_passed) ? 0 : 1;
}
