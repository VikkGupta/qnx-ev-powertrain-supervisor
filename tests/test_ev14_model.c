#include "ev14_model.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK_TRUE(name, condition) do { \
    ++tests_run; \
    if (condition) printf("[PASS] %s\n", name); \
    else { printf("[FAIL] %s (line %d)\n", name, __LINE__); ++tests_failed; } \
} while (0)

#define CHECK_NEAR(name, actual, expected, tolerance) \
    CHECK_TRUE(name, fabs((actual) - (expected)) <= (tolerance))

static void run_steps(ev14_params_t *p, ev14_state_t *s, ev14_input_t *in,
                      int count, double dt, ev14_output_t *out, int *rc_out)
{
    int i, rc = 0;
    for (i = 0; i < count; ++i) {
        rc = ev14_step_rk4(p, s, in, dt, out);
        if (rc != 0) break;
    }
    if (rc_out != NULL) *rc_out = rc;
}

static void test_nominal_parameters(void)
{
    ev14_params_t p;
    ev14_params_default(&p);
    CHECK_TRUE("default 14-DOF parameter set validates", ev14_params_validate(&p));
    CHECK_NEAR("total mass closes to 2000 kg", p.mass_sprung_kg + p.mass_unsprung_kg[0] +
               p.mass_unsprung_kg[1] + p.mass_unsprung_kg[2] + p.mass_unsprung_kg[3], 2000.0, 1e-9);
    CHECK_NEAR("wheelbase closes to 2.95 m", p.wheel_x_m[0] - p.wheel_x_m[2], 2.95, 1e-8);
    CHECK_NEAR("static normal loads balance weight", p.static_normal_load_N[0] + p.static_normal_load_N[1] +
               p.static_normal_load_N[2] + p.static_normal_load_N[3], 2000.0 * 9.81, 1e-6);
    p.mass_total_kg = 1800.0;
    CHECK_TRUE("invalid mass closure is rejected", !ev14_params_validate(&p));
}

static void test_static_equilibrium(void)
{
    ev14_params_t p;
    ev14_state_t s;
    ev14_input_t in;
    ev14_output_t out;
    int rc;
    ev14_params_default(&p);
    ev14_state_zero(&s, 0.0, &p);
    ev14_input_default(&in, &p);
    run_steps(&p, &s, &in, 3000, 0.001, &out, &rc);
    CHECK_TRUE("flat-road zero-input simulation runs", rc == 0);
    CHECK_TRUE("flat-road equilibrium remains finite", ev14_state_validate(&s));
    CHECK_TRUE("zero-input lateral drift remains small", fabs(s.v_mps) < 0.03);
    CHECK_TRUE("zero-input yaw rate remains small", fabs(s.r_radps) < 0.01);
    CHECK_TRUE("static tire normal loads stay non-negative", out.tire_normal_load_N[0] >= 0.0 &&
               out.tire_normal_load_N[1] >= 0.0 && out.tire_normal_load_N[2] >= 0.0 && out.tire_normal_load_N[3] >= 0.0);
    CHECK_TRUE("flat-road heave remains close to static equilibrium", fabs(s.z_m) < 1.0e-6);
}

static void test_drive_and_braking(void)
{
    ev14_params_t p;
    ev14_state_t s;
    ev14_input_t in;
    ev14_output_t out;
    double start_speed;
    int rc;
    ev14_params_default(&p);
    ev14_state_zero(&s, 10.0, &p);
    ev14_input_default(&in, &p);
    in.front_motor_torque_Nm = 120.0;
    in.rear_motor_torque_Nm = 180.0;
    start_speed = s.u_mps;
    run_steps(&p, &s, &in, 1200, 0.001, &out, &rc);
    CHECK_TRUE("dual-motor propulsion step succeeds", rc == 0);
    CHECK_TRUE("dual-motor propulsion increases speed", s.u_mps > start_speed + 0.1);
    CHECK_NEAR("front open differential splits wheel torque equally", out.wheel_drive_torque_Nm[EV14_W_FL],
               out.wheel_drive_torque_Nm[EV14_W_FR], 1.0e-9);
    CHECK_NEAR("rear open differential splits wheel torque equally", out.wheel_drive_torque_Nm[EV14_W_RL],
               out.wheel_drive_torque_Nm[EV14_W_RR], 1.0e-9);
    in.front_motor_torque_Nm = 0.0;
    in.rear_motor_torque_Nm = 0.0;
    in.brake_torque_Nm[0] = 900.0;
    in.brake_torque_Nm[1] = 900.0;
    in.brake_torque_Nm[2] = 700.0;
    in.brake_torque_Nm[3] = 700.0;
    start_speed = s.u_mps;
    run_steps(&p, &s, &in, 900, 0.001, &out, &rc);
    CHECK_TRUE("four-wheel friction braking step succeeds", rc == 0);
    CHECK_TRUE("friction braking reduces speed", s.u_mps < start_speed);
}

static void test_steering_roll_yaw(void)
{
    ev14_params_t p;
    ev14_state_t s;
    ev14_input_t in;
    ev14_output_t out;
    int rc;
    ev14_params_default(&p);
    ev14_state_zero(&s, 15.0, &p);
    ev14_input_default(&in, &p);
    in.steering_angle_rad = 0.04;
    run_steps(&p, &s, &in, 1000, 0.001, &out, &rc);
    CHECK_TRUE("steered vehicle simulation runs", rc == 0);
    CHECK_TRUE("steering produces yaw response", fabs(s.r_radps) > 0.005);
    CHECK_TRUE("steering produces lateral acceleration", fabs(out.ay_body_mps2) > 0.05);
    CHECK_TRUE("steering produces body roll response", fabs(s.roll_rad) > 1.0e-5);
}

static void test_pitch_and_heave(void)
{
    ev14_params_t p;
    ev14_state_t s;
    ev14_input_t in;
    ev14_output_t out;
    int rc;
    ev14_params_default(&p);
    ev14_state_zero(&s, 12.0, &p);
    ev14_input_default(&in, &p);
    in.front_motor_torque_Nm = 100.0;
    in.rear_motor_torque_Nm = 140.0;
    run_steps(&p, &s, &in, 1000, 0.001, &out, &rc);
    CHECK_TRUE("longitudinal acceleration simulation runs", rc == 0);
    CHECK_TRUE("longitudinal acceleration produces pitch response", fabs(s.pitch_rad) > 1.0e-6);

    ev14_state_zero(&s, 0.0, &p);
    ev14_input_default(&in, &p);
    in.road_height_m[EV14_W_FL] = 0.02;
    run_steps(&p, &s, &in, 400, 0.001, &out, &rc);
    CHECK_TRUE("single-wheel road bump simulation runs", rc == 0);
    CHECK_TRUE("road bump excites unsprung vertical motion", fabs(s.wheel_z_m[EV14_W_FL]) > 1.0e-4);
    CHECK_TRUE("road bump is coupled into body heave or pitch", fabs(s.z_m) + fabs(s.pitch_rad) > 1.0e-7);
}

static void test_tire_friction_ellipse(void)
{
    ev14_params_t p;
    ev14_state_t s, d;
    ev14_input_t in;
    ev14_output_t out;
    int i, ok = 1;
    ev14_params_default(&p);
    ev14_state_zero(&s, 20.0, &p);
    ev14_input_default(&in, &p);
    in.steering_angle_rad = 0.25;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) in.road_friction[i] = 0.30;
    CHECK_TRUE("high-slip tire evaluation succeeds", ev14_evaluate(&p, &s, &in, &d, &out) == 0);
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        if (out.friction_utilization[i] > 1.00001 || out.friction_utilization[i] < 0.0) ok = 0;
    }
    CHECK_TRUE("combined tire forces remain inside friction ellipse", ok);
    in.road_height_m[EV14_W_FL] = 5.0;
    CHECK_TRUE("tire normal load remains bounded under extreme road input", ev14_evaluate(&p, &s, &in, &d, &out) == 0 &&
               out.tire_normal_load_N[EV14_W_FL] <= 2.5 * p.static_normal_load_N[EV14_W_FL] + 1.0e-6);
}

static void test_invalid_inputs_and_step_bounds(void)
{
    ev14_params_t p;
    ev14_state_t s;
    ev14_input_t in;
    ev14_output_t out;
    ev14_params_default(&p);
    ev14_state_zero(&s, 5.0, &p);
    ev14_input_default(&in, &p);
    CHECK_TRUE("RK4 rejects oversized step", ev14_step_rk4(&p, &s, &in, 0.02, &out) != 0);
    in.steering_angle_rad = NAN;
    CHECK_TRUE("model rejects NaN actuator input", ev14_evaluate(&p, &s, &in, &s, &out) != 0);
}

static void test_trajectory_supervisor(void)
{
    ev14_params_t p;
    ev14_motion_limits_t lim;
    ev14_trajectory_point_t prev, cur;
    ev14_motion_assessment_t a;
    ev14_params_default(&p);
    ev14_motion_limits_default(&lim, &p);
    memset(&prev, 0, sizeof(prev));
    memset(&cur, 0, sizeof(cur));
    prev.timestamp_s = 1.00;
    cur.timestamp_s = 1.05;
    cur.speed_mps = 15.0;
    cur.road_friction = 0.95;
    CHECK_TRUE("nominal straight trajectory is accepted", ev14_motion_assess(&p, &lim, &cur, &prev, &a) == 0 &&
               a.verdict == EV14_VERDICT_ACCEPT && a.flags == EV14_FLAG_NONE);

    cur.curvature_inv_m = 0.08;
    prev.curvature_inv_m = 0.08;
    cur.speed_mps = 20.0;
    cur.road_friction = 0.30;
    CHECK_TRUE("low-friction high-curvature path is limited", ev14_motion_assess(&p, &lim, &cur, &prev, &a) == 0 &&
               a.verdict == EV14_VERDICT_LIMIT && (a.flags & EV14_FLAG_DYNAMIC_LIMIT) != 0u);

    cur.timestamp_s = 1.50;
    CHECK_TRUE("stale trajectory gap is rejected", ev14_motion_assess(&p, &lim, &cur, &prev, &a) == 0 &&
               a.verdict == EV14_VERDICT_REJECT && (a.flags & EV14_FLAG_CONTINUITY) != 0u);

    cur.timestamp_s = 1.05;
    cur.speed_mps = -1.0;
    CHECK_TRUE("invalid negative speed is rejected", ev14_motion_assess(&p, &lim, &cur, NULL, &a) == 0 &&
               a.verdict == EV14_VERDICT_REJECT && (a.flags & EV14_FLAG_INVALID_INPUT) != 0u);
    cur.speed_mps = 10.0;
    lim.max_sample_gap_s = 0.0;
    CHECK_TRUE("invalid motion limits are rejected", ev14_motion_assess(&p, &lim, &cur, NULL, &a) == 0 &&
               a.verdict == EV14_VERDICT_REJECT && (a.flags & EV14_FLAG_INVALID_INPUT) != 0u);
}

static void test_long_run_stability(void)
{
    ev14_params_t p;
    ev14_state_t s;
    ev14_input_t in;
    ev14_output_t out;
    int rc;
    ev14_params_default(&p);
    ev14_state_zero(&s, 8.0, &p);
    ev14_input_default(&in, &p);
    in.front_motor_torque_Nm = 50.0;
    in.rear_motor_torque_Nm = 75.0;
    in.steering_angle_rad = 0.015;
    run_steps(&p, &s, &in, 5000, 0.001, &out, &rc);
    CHECK_TRUE("5000-step 14-DOF run completes", rc == 0);
    CHECK_TRUE("5000-step state remains finite", ev14_state_validate(&s));
    CHECK_TRUE("5000-step speed remains in plausible test range", s.u_mps > 0.0 && s.u_mps < 80.0);
}

int main(void)
{
    printf("EV14 14-DOF vehicle model and motion-supervisor tests\n");
    test_nominal_parameters();
    test_static_equilibrium();
    test_drive_and_braking();
    test_steering_roll_yaw();
    test_pitch_and_heave();
    test_tire_friction_ellipse();
    test_invalid_inputs_and_step_bounds();
    test_trajectory_supervisor();
    test_long_run_stability();
    printf("\nTests run: %d | Passed: %d | Failed: %d\n", tests_run, tests_run - tests_failed, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
