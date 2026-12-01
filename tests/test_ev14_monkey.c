/*
 * EV14 deterministic monkey / adversarial API test.
 * Offline only: this calls in-memory model APIs; it never sends commands to hardware.
 * Seed is fixed so every finding is reproducible across host and QNX builds.
 */
#include "vehicle_motion_system.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long checks;
static unsigned long passed;
static unsigned long findings;
static uint64_t rng_state = UINT64_C(0x4d4f4e4b45593331); /* "MONKEY31" */

#define CHECK(label, condition) do { \
    ++checks; \
    if (condition) { ++passed; printf("[PASS] %s\n", label); } \
    else { ++findings; printf("[FINDING] %s\n", label); } \
} while (0)

static uint64_t next_u64(void)
{
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return x * UINT64_C(2685821657736338717);
}

static double rand_unit(void)
{
    return (double)(next_u64() >> 11) * (1.0 / 9007199254740992.0);
}

static double rand_range(double lo, double hi)
{
    return lo + (hi - lo) * rand_unit();
}

static int finite_state(const ev14_state_t *s)
{
    return ev14_state_validate(s);
}

static int finite_derivative(const ev14_state_t *d)
{
    const double values[] = {
        d->x_m, d->y_m, d->z_m, d->roll_rad, d->pitch_rad, d->yaw_rad,
        d->u_mps, d->v_mps, d->w_mps, d->p_radps, d->q_radps, d->r_radps,
        d->wheel_z_m[0], d->wheel_z_m[1], d->wheel_z_m[2], d->wheel_z_m[3],
        d->wheel_vz_mps[0], d->wheel_vz_mps[1], d->wheel_vz_mps[2], d->wheel_vz_mps[3],
        d->wheel_angle_rad[0], d->wheel_angle_rad[1], d->wheel_angle_rad[2], d->wheel_angle_rad[3],
        d->wheel_omega_radps[0], d->wheel_omega_radps[1], d->wheel_omega_radps[2], d->wheel_omega_radps[3]
    };
    size_t i;
    for (i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (!isfinite(values[i])) return 0;
    return 1;
}

static int finite_telemetry(const vehicle_motion_telemetry_t *t)
{
    int i;
    const double values[] = {
        t->time_s, t->state.x_m, t->state.y_m, t->state.z_m,
        t->state.u_mps, t->state.v_mps, t->state.w_mps,
        t->state.roll_rad, t->state.pitch_rad, t->state.yaw_rad,
        t->vehicle.ax_body_mps2, t->vehicle.ay_body_mps2,
        t->powertrain.battery_voltage_v, t->powertrain.battery_current_a,
        t->powertrain.battery_soc_0_1, t->integrity.estimated_temperature_c
    };
    size_t n;
    for (n = 0; n < sizeof(values) / sizeof(values[0]); ++n)
        if (!isfinite(values[n])) return 0;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        if (!isfinite(t->vehicle.tire_normal_load_N[i]) ||
            !isfinite(t->vehicle.friction_utilization[i]) ||
            !isfinite(t->state.wheel_omega_radps[i]) ||
            !isfinite(t->powertrain.front_friction_brake_torque_nm[i])) return 0;
    }
    return 1;
}

static void test_null_and_initialisation_guards(void)
{
    ev14_params_t vp;
    ev14_state_t state, deriv;
    ev14_input_t input;
    ev14_output_t output;
    ev14_powertrain_params_t pp;
    ev14_powertrain_state_t ps;
    ev14_powertrain_output_t po;
    ev14_supervisor_state_t ss;
    ev14_supervisor_sample_t sm;
    ev14_supervisor_report_t sr;
    vehicle_motion_system_t sys;
    vehicle_motion_input_t vi;
    vehicle_motion_telemetry_t vt;

    ev14_params_default(&vp);
    ev14_powertrain_params_default(&pp);
    ev14_state_zero(&state, 10.0, &vp);
    ev14_input_default(&input, &vp);
    ev14_powertrain_state_init(&ps, &pp);
    memset(&sm, 0, sizeof(sm));
    memset(&sr, 0, sizeof(sr));
    vehicle_motion_input_default(&vi, &vp);

    CHECK("null vehicle parameter pointer rejected", !ev14_params_validate(NULL));
    CHECK("null vehicle state pointer rejected", !ev14_state_validate(NULL));
    CHECK("null powertrain parameter pointer rejected", !ev14_powertrain_params_validate(NULL));
    CHECK("null system initialisation rejected", vehicle_motion_system_init(NULL, 0.0) != 0);
    CHECK("negative initial speed rejected", vehicle_motion_system_init(&sys, -1.0) != 0);
    CHECK("NaN initial speed rejected", vehicle_motion_system_init(&sys, NAN) != 0);
    CHECK("infinite initial speed rejected", vehicle_motion_system_init(&sys, INFINITY) != 0);
    CHECK("null evaluate arguments rejected", ev14_evaluate(NULL, &state, &input, &deriv, &output) != 0);
    CHECK("null RK4 state rejected", ev14_step_rk4(&vp, NULL, &input, 0.001, &output) != 0);
    CHECK("null powertrain state rejected", ev14_powertrain_step(&pp, NULL, 0.01, 0.0, 0.0, 0.0, 0.0, &po) != 0);
    CHECK("null supervisor sample rejected", ev14_supervisor_update(&ss, &pp, NULL, &sr) != 0);
    CHECK("null system input rejected", vehicle_motion_system_step(&sys, NULL, 0.01, &vt) != 0);
}

static void test_parameter_and_state_poisoning(void)
{
    ev14_params_t p, bad;
    ev14_state_t s;
    int i;

    ev14_params_default(&p);
    CHECK("nominal vehicle parameters validate", ev14_params_validate(&p));
    bad = p; bad.mass_total_kg = NAN;
    CHECK("NaN total mass rejected", !ev14_params_validate(&bad));
    bad = p; bad.mass_sprung_kg = INFINITY;
    CHECK("infinite sprung mass rejected", !ev14_params_validate(&bad));
    bad = p; bad.gravity_mps2 = -1.0;
    CHECK("negative gravity rejected", !ev14_params_validate(&bad));
    bad = p; bad.Izz_kgm2 = 0.0;
    CHECK("zero yaw inertia rejected", !ev14_params_validate(&bad));
    bad = p; bad.tire_radius_m = -0.1;
    CHECK("negative tire radius rejected", !ev14_params_validate(&bad));
    bad = p; bad.mass_unsprung_kg[EV14_W_FL] = NAN;
    CHECK("NaN corner unsprung mass rejected", !ev14_params_validate(&bad));
    bad = p; bad.static_normal_load_N[EV14_W_RR] = 0.0;
    CHECK("zero static wheel load rejected", !ev14_params_validate(&bad));
    bad = p; bad.front_gear_efficiency = 1.01;
    CHECK("gear efficiency above one rejected", !ev14_params_validate(&bad));
    bad = p; bad.front_motor_torque_max_Nm = -1.0;
    CHECK("negative motor torque rating rejected", !ev14_params_validate(&bad));
    bad = p; bad.integration_step_s = 0.0;
    CHECK("zero integration step rejected", !ev14_params_validate(&bad));

    /* These fields are consumed by the model but currently are not fully screened. */
    bad = p; bad.cg_height_m = NAN;
    if (ev14_params_validate(&bad))
        CHECK("FINDING: NaN CG height is currently accepted by parameter validation", 0);
    else
        CHECK("NaN CG height rejected", 1);
    bad = p; bad.suspension_friction_N[EV14_W_FL] = NAN;
    if (ev14_params_validate(&bad))
        CHECK("FINDING: NaN suspension friction is currently accepted by parameter validation", 0);
    else
        CHECK("NaN suspension friction rejected", 1);

    ev14_state_zero(&s, 10.0, &p);
    CHECK("nominal vehicle state validates", ev14_state_validate(&s));
    s.yaw_rad = NAN;
    CHECK("NaN yaw state rejected", !ev14_state_validate(&s));
    ev14_state_zero(&s, 10.0, &p);
    s.wheel_omega_radps[EV14_W_RL] = INFINITY;
    CHECK("infinite wheel speed rejected", !ev14_state_validate(&s));
    ev14_state_zero(&s, 10.0, &p);
    s.u_mps = 1.0e300;
    if (ev14_state_validate(&s))
        CHECK("FINDING: physically absurd finite vehicle speed passes finite-only state validation", 0);
    else
        CHECK("absurd vehicle speed rejected", 1);

    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        ev14_state_zero(&s, 10.0, &p);
        s.wheel_z_m[i] = NAN;
        CHECK("NaN unsprung displacement rejected", !ev14_state_validate(&s));
    }
}

static void test_model_signal_poisoning(void)
{
    ev14_params_t p;
    ev14_state_t s, d;
    ev14_input_t in;
    ev14_output_t out;
    int i;

    ev14_params_default(&p);
    ev14_state_zero(&s, 15.0, &p);
    ev14_input_default(&in, &p);

    in.steering_angle_rad = NAN;
    CHECK("NaN steering signal rejected by plant evaluator", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
    ev14_input_default(&in, &p); in.front_motor_torque_Nm = INFINITY;
    CHECK("infinite front torque signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
    ev14_input_default(&in, &p); in.rear_motor_torque_Nm = -INFINITY;
    CHECK("negative-infinite rear torque signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
    ev14_input_default(&in, &p); in.road_grade_rad = NAN;
    CHECK("NaN grade signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
    ev14_input_default(&in, &p); in.road_bank_rad = INFINITY;
    CHECK("infinite bank signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);

    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        ev14_input_default(&in, &p); in.brake_torque_Nm[i] = NAN;
        CHECK("NaN individual wheel brake signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
        ev14_input_default(&in, &p); in.road_height_m[i] = INFINITY;
        CHECK("infinite individual road-height signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
        ev14_input_default(&in, &p); in.road_friction[i] = NAN;
        CHECK("NaN individual friction signal rejected", ev14_evaluate(&p, &s, &in, &d, &out) != 0);
    }

    /* Finite but absurd commands should be clipped at component limits. */
    ev14_input_default(&in, &p);
    in.steering_angle_rad = 1.0e6;
    in.front_motor_torque_Nm = 1.0e9;
    in.rear_motor_torque_Nm = -1.0e9;
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) in.brake_torque_Nm[i] = 1.0e9;
    CHECK("finite extreme actuator commands do not make evaluator fail", ev14_evaluate(&p, &s, &in, &d, &out) == 0);
    CHECK("finite extreme actuator commands leave finite derivatives", finite_derivative(&d));
    for (i = 0; i < EV14_WHEEL_COUNT; ++i) {
        CHECK("extreme wheel brake request is bounded", fabs(out.wheel_brake_torque_signed_Nm[i]) <=
              ((i < 2) ? p.front_brake_torque_max_Nm : p.rear_brake_torque_max_Nm) + 1e-6);
    }

    /* RK4 must not mutate state on invalid step size. */
    ev14_state_zero(&s, 15.0, &p);
    {
        ev14_state_t before = s;
        CHECK("RK4 rejects zero timestep", ev14_step_rk4(&p, &s, &in, 0.0, &out) != 0);
        CHECK("RK4 rejection leaves state unchanged", memcmp(&s, &before, sizeof(s)) == 0);
        CHECK("RK4 rejects NaN timestep", ev14_step_rk4(&p, &s, &in, NAN, &out) != 0);
        CHECK("RK4 rejects oversized timestep", ev14_step_rk4(&p, &s, &in, 0.02, &out) != 0);
    }
}

static void test_motion_gate_fuzz(void)
{
    ev14_params_t p;
    ev14_motion_limits_t l;
    ev14_trajectory_point_t cur, prev;
    ev14_motion_assessment_t a;

    ev14_params_default(&p);
    ev14_motion_limits_default(&l, &p);
    memset(&cur, 0, sizeof(cur));
    cur.timestamp_s = 0.01;
    cur.speed_mps = 20.0;
    cur.road_friction = 0.95;
    cur.curvature_inv_m = 0.01;
    CHECK("nominal motion point is assessed", ev14_motion_assess(&p, &l, &cur, NULL, &a) == 0);
    cur.speed_mps = -1.0;
    CHECK("negative trajectory speed is rejected by verdict", ev14_motion_assess(&p, &l, &cur, NULL, &a) == 0 && a.verdict == EV14_VERDICT_REJECT && (a.flags & EV14_FLAG_INVALID_INPUT));

    cur.speed_mps = 20.0;
    l.max_longitudinal_accel_mps2 = NAN;
    if (ev14_motion_assess(&p, &l, &cur, NULL, &a) == 0 && a.verdict != EV14_VERDICT_REJECT)
        CHECK("FINDING: NaN longitudinal acceleration limit is not rejected", 0);
    else
        CHECK("NaN motion limit rejected", 1);

    ev14_motion_limits_default(&l, &p);
    cur.speed_mps = 20.0;
    prev = cur; prev.timestamp_s = 0.0; prev.curvature_inv_m = 0.0;
    cur.timestamp_s = 0.01; cur.curvature_inv_m = 1.0;
    CHECK("telemetry discontinuity is rejected by trajectory gate", ev14_motion_assess(&p, &l, &cur, &prev, &a) == 0 && a.verdict == EV14_VERDICT_REJECT && (a.flags & EV14_FLAG_CONTINUITY));
}

static void test_powertrain_fuzz(void)
{
    ev14_powertrain_params_t p, badp;
    ev14_powertrain_state_t s, before;
    ev14_powertrain_output_t o;

    ev14_powertrain_params_default(&p);
    CHECK("nominal powertrain parameter set validates", ev14_powertrain_params_validate(&p));
    badp = p; badp.resistance_25c_ohm = NAN;
    CHECK("NaN battery resistance rejected", !ev14_powertrain_params_validate(&badp));
    badp = p; badp.front_motor_efficiency = 1.5;
    CHECK("motor efficiency above one rejected", !ev14_powertrain_params_validate(&badp));
    badp = p; badp.initial_temperature_c = NAN;
    if (ev14_powertrain_params_validate(&badp))
        CHECK("FINDING: NaN initial battery temperature passes powertrain parameter validation", 0);
    else
        CHECK("NaN initial battery temperature rejected", 1);

    ev14_powertrain_state_init(&s, &p);
    before = s;
    CHECK("powertrain rejects accelerator below zero", ev14_powertrain_step(&p, &s, 0.01, -0.01, 0.0, 0.0, 0.0, &o) != 0);
    CHECK("powertrain invalid input does not mutate state", memcmp(&s, &before, sizeof(s)) == 0);
    CHECK("powertrain rejects brake above one", ev14_powertrain_step(&p, &s, 0.01, 0.0, 1.01, 0.0, 0.0, &o) != 0);
    CHECK("powertrain rejects NaN front motor speed", ev14_powertrain_step(&p, &s, 0.01, 0.0, 0.0, NAN, 0.0, &o) != 0);
    CHECK("powertrain rejects infinite timestep", ev14_powertrain_step(&p, &s, INFINITY, 0.0, 0.0, 0.0, 0.0, &o) != 0);

    s.soc_0_1 = NAN; before = s;
    CHECK("powertrain rejects NaN SOC", ev14_powertrain_step(&p, &s, 0.01, 0.2, 0.0, 0.0, 0.0, &o) != 0);
    CHECK("NaN SOC rejection is non-mutating", memcmp(&s, &before, sizeof(s)) == 0);
    ev14_powertrain_state_init(&s, &p); s.battery_temperature_c = NAN; before = s;
    CHECK("powertrain rejects NaN pack temperature", ev14_powertrain_step(&p, &s, 0.01, 0.2, 0.0, 0.0, 0.0, &o) != 0);
    CHECK("NaN temperature rejection is non-mutating", memcmp(&s, &before, sizeof(s)) == 0);

    /* Boundary recovery: finite SOC excursions currently get clamped into the allowed band. */
    ev14_powertrain_state_init(&s, &p); s.soc_0_1 = -0.05;
    CHECK("finite under-range SOC is safely clamped or rejected", ev14_powertrain_step(&p, &s, 0.01, 0.0, 0.0, 0.0, 0.0, &o) != 0 || (s.soc_0_1 >= p.min_soc_0_1 && s.soc_0_1 <= p.max_soc_0_1));
    ev14_powertrain_state_init(&s, &p); s.soc_0_1 = 1.05;
    CHECK("finite over-range SOC is safely clamped or rejected", ev14_powertrain_step(&p, &s, 0.01, 0.0, 0.0, 0.0, 0.0, &o) != 0 || (s.soc_0_1 >= p.min_soc_0_1 && s.soc_0_1 <= p.max_soc_0_1));
}

static void test_integrated_api_atomicity_and_bounds(void)
{
    vehicle_motion_system_t sys;
    vehicle_motion_input_t in;
    vehicle_motion_telemetry_t t;
    double soc_before, temp_before, time_before;
    uint32_t seq_before;
    vehicle_motion_system_t system_before;
    vehicle_motion_telemetry_t telemetry_before;
    int rc;

    CHECK("integrated system initialises for monkey tests", vehicle_motion_system_init(&sys, 10.0) == 0);
    vehicle_motion_input_default(&in, &sys.vehicle_params);

    in.road_height_m[0] = NAN;
    soc_before = sys.powertrain_state.soc_0_1;
    temp_before = sys.powertrain_state.battery_temperature_c;
    time_before = sys.time_s;
    seq_before = sys.sequence;
    system_before = sys;
    memset(&t, 0xA5, sizeof(t));
    telemetry_before = t;
    rc = vehicle_motion_system_step(&sys, &in, 0.01, &t);
    if (rc != 0 && sys.powertrain_state.soc_0_1 == soc_before &&
        sys.powertrain_state.battery_temperature_c == temp_before &&
        sys.time_s == time_before && sys.sequence == seq_before &&
        memcmp(&sys, &system_before, sizeof(sys)) == 0 &&
        memcmp(&t, &telemetry_before, sizeof(t)) == 0)
        CHECK("NaN road-height is rejected atomically; system and telemetry are unchanged", 1);
    else
        CHECK("NaN road-height rejection leaves no partial state or telemetry mutation", 0);

    CHECK("system can be reinitialised after rejected malformed input", vehicle_motion_system_init(&sys, 10.0) == 0);
    vehicle_motion_input_default(&in, &sys.vehicle_params);
    in.steering_angle_rad = 4.0; /* finite but far beyond the 35-degree road-wheel bound */
    rc = vehicle_motion_system_step(&sys, &in, 0.01, &t);
    if (rc != 0)
        CHECK("out-of-range road-wheel steering rejected", 1);
    else
        CHECK("FINDING: finite steering request beyond configured road-wheel limit is accepted/clamped", 0);

    CHECK("system reinitialises after steering probe", vehicle_motion_system_init(&sys, 10.0) == 0);
    vehicle_motion_input_default(&in, &sys.vehicle_params);
    in.road_friction = 10.0;
    rc = vehicle_motion_system_step(&sys, &in, 0.01, &t);
    if (rc != 0)
        CHECK("road friction above CLI envelope rejected by API", 1);
    else
        CHECK("FINDING: road friction above configured CLI envelope accepted by API", 0);

    CHECK("system reinitialises after friction probe", vehicle_motion_system_init(&sys, 10.0) == 0);
    vehicle_motion_input_default(&in, &sys.vehicle_params);
    sys.mode = (ev14_supervisor_mode_t)-1;
    system_before = sys;
    memset(&t, 0x5A, sizeof(t));
    telemetry_before = t;
    rc = vehicle_motion_system_step(&sys, &in, 0.01, &t);
    if (rc != 0 && memcmp(&sys, &system_before, sizeof(sys)) == 0 &&
        memcmp(&t, &telemetry_before, sizeof(t)) == 0)
        CHECK("invalid negative supervisor mode rejected atomically", 1);
    else
        CHECK("FINDING: invalid negative supervisor mode is not rejected atomically", 0);

    CHECK("system reinitialises for randomized valid-input stress", vehicle_motion_system_init(&sys, 10.0) == 0);
    {
        unsigned int i;
        unsigned int completed = 0u;
        for (i = 0; i < 1000u; ++i) {
            vehicle_motion_input_default(&in, &sys.vehicle_params);
            in.steering_angle_rad = rand_range(-30.0, 30.0) * EV14_DEG_TO_RAD;
            in.steering_target_angle_rad = in.steering_angle_rad;
            in.accelerator_0_1 = rand_range(0.0, 1.0);
            in.brake_0_1 = (i % 7u == 0u) ? rand_range(0.0, 1.0) : 0.0;
            in.road_friction = rand_range(0.10, 1.50);
            in.road_grade_rad = rand_range(-0.10, 0.10);
            in.road_bank_rad = rand_range(-0.12, 0.12);
            in.road_height_m[0] = rand_range(-0.03, 0.03);
            in.road_height_m[1] = rand_range(-0.03, 0.03);
            in.road_height_m[2] = rand_range(-0.03, 0.03);
            in.road_height_m[3] = rand_range(-0.03, 0.03);
            if (vehicle_motion_system_init(&sys, rand_range(0.0, 35.0)) != 0) break;
            rc = vehicle_motion_system_step(&sys, &in, 0.01, &t);
            if (rc != 0 || !finite_state(&sys.vehicle_state) || !finite_telemetry(&t)) break;
            if (t.powertrain.battery_soc_0_1 < sys.powertrain_params.min_soc_0_1 - 1e-12 ||
                t.powertrain.battery_soc_0_1 > sys.powertrain_params.max_soc_0_1 + 1e-12) break;
            ++completed;
        }
        if (completed == 1000u)
            CHECK("1000 seeded bounded random integrated input cases remain finite and within SOC envelope", 1);
        else
            CHECK("1000 seeded bounded random integrated input cases remain finite and within SOC envelope", 0);
    }
}

int main(void)
{
    printf("EV14 CRAZY MONKEY TEST v0.4.4 | seed=0x4d4f4e4b45593331 | offline API fuzz\n");
    test_null_and_initialisation_guards();
    test_parameter_and_state_poisoning();
    test_model_signal_poisoning();
    test_motion_gate_fuzz();
    test_powertrain_fuzz();
    test_integrated_api_atomicity_and_bounds();
    printf("\nMONKEY SUMMARY: checks=%lu passed=%lu findings=%lu seed=0x4d4f4e4b45593331\n",
           checks, passed, findings);
    if (findings != 0u) {
        printf("MONKEY GATE: FAIL — %lu robustness findings remain.\n", findings);
        return 2;
    }
    printf("MONKEY GATE: CLEAN — all API probes passed.\n");
    return 0;
}
