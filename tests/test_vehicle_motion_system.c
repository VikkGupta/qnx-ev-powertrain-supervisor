#include "vehicle_motion_system.h"
#include <math.h>
#include <stdio.h>

static int tests_run, tests_passed;
#define CHECK(name, cond) do { tests_run++; if (cond) { tests_passed++; printf("[PASS] %s\n", name); } else { printf("[FAIL] %s\n", name); } } while (0)

int main(void)
{
    vehicle_motion_system_t sys;
    vehicle_motion_input_t input;
    vehicle_motion_telemetry_t t;
    int rc, k;
    CHECK("integrated system initialises with shared EV14 configuration", vehicle_motion_system_init(&sys, 40.0 / 3.6) == 0);
    vehicle_motion_input_default(&input, &sys.vehicle_params);
    input.steering_angle_rad = 2.0 * EV14_DEG_TO_RAD;
    input.accelerator_0_1 = 0.35;
    rc = vehicle_motion_system_step(&sys, &input, 0.01, &t);
    CHECK("integrated 10 ms control step succeeds", rc == 0);
    CHECK("sequence increments to one", t.sequence == 1u);
    CHECK("vehicle state remains finite", ev14_state_validate(&t.state));
    CHECK("motor torques are connected to the EV14 plant", t.powertrain.applied_front_motor_torque_nm > 0.0 && t.powertrain.applied_rear_motor_torque_nm > 0.0);
    CHECK("battery voltage is in the 700 V pack operating range", t.powertrain.battery_voltage_v > 600.0 && t.powertrain.battery_voltage_v < 850.0);
    CHECK("integrity observer is valid", t.integrity.observer_valid == 1u);
    CHECK("steering actuator follows target with rate/lag dynamics", t.steering_angle_rad > 0.0 && t.steering_angle_rad < t.steering_target_angle_rad);
    CHECK("initial sample does not create SOC delta false-positive", (t.integrity.immediate_flags & EV14_INT_SOC_CURRENT) == 0u);

    for (k = 1; k < 500; ++k) {
        rc = vehicle_motion_system_step(&sys, &input, 0.01, &t);
        if (rc != 0) break;
    }
    CHECK("5 second integrated run completes 500 control ticks", rc == 0 && t.sequence == 500u);
    CHECK("integrated run remains finite", ev14_state_validate(&t.state));
    CHECK("SOC decreases in propulsion run", t.powertrain.battery_soc_0_1 < 0.80);
    CHECK("nominal run has no persistent integrity faults", t.integrity.persistent_flags == 0u);
    CHECK("integrated telemetry carries motion verdict", t.motion.verdict <= EV14_VERDICT_REJECT);

    input.accelerator_0_1 = 0.0;
    input.brake_0_1 = 0.60;
    rc = vehicle_motion_system_step(&sys, &input, 0.01, &t);
    CHECK("braking integration step succeeds", rc == 0);
    CHECK("braking output includes regenerative torque", t.powertrain.applied_front_motor_torque_nm <= 0.0 && t.powertrain.applied_rear_motor_torque_nm <= 0.0);
    CHECK("braking output includes brake blending data", t.powertrain.actual_regen_wheel_torque_nm > 0.0);
    CHECK("friction braking supplements regenerative braking", t.powertrain.front_friction_brake_torque_nm[0] > 0.0 && t.powertrain.front_friction_brake_torque_nm[2] > 0.0);
    CHECK("brake actuator applies rate-limited wheel torque", t.powertrain.front_friction_brake_torque_nm[0] <= sys.powertrain_params.brake_torque_slew_nmps * 0.01 + 1e-9);

    printf("\nVehicle-motion integration tests: %d | passed: %d | failed: %d\n", tests_run, tests_passed, tests_run - tests_passed);
    return (tests_run == tests_passed) ? 0 : 1;
}
