#include "ev14_supervisor.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int tests_run, tests_passed;
#define CHECK(name, cond) do { tests_run++; if (cond) { tests_passed++; printf("[PASS] %s\n", name); } else { printf("[FAIL] %s\n", name); } } while (0)

static void nominal_sample(ev14_supervisor_sample_t *s, const ev14_powertrain_params_t *p, uint32_t seq)
{
    double soc = p->initial_soc_0_1;
    double ocv = ev14_powertrain_ocv_from_soc(p, soc);
    double r = p->resistance_25c_ohm;
    double dc = 14000.0 / p->front_motor_efficiency +
                21000.0 / p->rear_motor_efficiency + p->auxiliary_power_w;
    double i = dc / (ocv - 0.5 * r * dc / ocv);
    double v = ocv - i * r;
    memset(s, 0, sizeof(*s));
    s->sequence = seq;
    s->dt_s = 0.01;
    s->battery_soc_0_1 = soc;
    s->battery_current_a = i;
    s->battery_voltage_v = v;
    s->battery_terminal_power_w = v * i;
    s->battery_temperature_reported_c = 25.0;
    s->front_motor_mechanical_power_w = 14000.0;
    s->rear_motor_mechanical_power_w = 21000.0;
}

int main(void)
{
    ev14_powertrain_params_t p;
    ev14_supervisor_state_t state;
    ev14_supervisor_sample_t sample;
    ev14_supervisor_report_t report;
    ev14_motion_assessment_t motion;
    ev14_powertrain_params_default(&p);
    ev14_supervisor_init(&state, &p);
    nominal_sample(&sample, &p, 1u);
    CHECK("nominal supervisor sample is accepted", ev14_supervisor_update(&state, &p, &sample, &report) == 0);
    CHECK("nominal sample has valid observer", report.observer_valid == 1u);
    CHECK("first sample does not create SOC-current false positive", (report.immediate_flags & EV14_INT_SOC_CURRENT) == 0u);
    sample.sequence = 2u;
    sample.battery_soc_0_1 -= sample.battery_current_a * sample.dt_s / (p.capacity_ah * 3600.0);
    CHECK("second nominal sample updates", ev14_supervisor_update(&state, &p, &sample, &report) == 0);
    CHECK("nominal thermal residual stays below threshold", fabs(report.thermal_residual_c) < 1.0);
    CHECK("nominal voltage residual stays below threshold", fabs(report.voltage_residual_v) < 5.0);
    CHECK("nominal sample has no immediate integrity flags", report.immediate_flags == 0u);

    sample.sequence = 4u;
    sample.battery_temperature_reported_c = 34.0;
    CHECK("sequence discontinuity is detected", ev14_supervisor_update(&state, &p, &sample, &report) == 0 && (report.immediate_flags & EV14_INT_SEQUENCE_GAP) != 0u);

    ev14_supervisor_init(&state, &p);
    nominal_sample(&sample, &p, 1u);
    for (unsigned int n = 0u; n < 3u; ++n) {
        sample.sequence = n + 1u;
        sample.battery_temperature_reported_c = 34.0;
        ev14_supervisor_update(&state, &p, &sample, &report);
    }
    CHECK("thermal bias becomes persistent after three samples", (report.persistent_flags & EV14_INT_THERMAL) != 0u);
    memset(&motion, 0, sizeof(motion));
    motion.verdict = EV14_VERDICT_ACCEPT;
    CHECK("persistent thermal integrity fault requests SAFE mode", ev14_supervisor_arbitrate(&report, &motion, 34.0, 0.8, &p) == EV14_MODE_SAFE);

    ev14_supervisor_init(&state, &p);
    nominal_sample(&sample, &p, 1u);
    sample.battery_voltage_v += 10.0;
    ev14_supervisor_update(&state, &p, &sample, &report);
    CHECK("voltage model bias is detected immediately", (report.immediate_flags & EV14_INT_VOLTAGE) != 0u);

    printf("\nEV14 supervisor tests: %d | passed: %d | failed: %d\n", tests_run, tests_passed, tests_run - tests_passed);
    return (tests_run == tests_passed) ? 0 : 1;
}
