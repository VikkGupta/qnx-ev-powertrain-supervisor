#include "vehicle_motion_system.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_finite_double(const char *arg, double *out)
{
    char *end = NULL;
    double value;
    if (arg == NULL || out == NULL || *arg == '\0') return 0;
    errno = 0;
    value = strtod(arg, &end);
    if (end == arg || end == NULL || *end != '\0' || errno == ERANGE || !isfinite(value)) return 0;
    *out = value;
    return 1;
}

static int parse_arguments(int argc, char **argv,
                           double *duration_s, double *initial_speed_kph,
                           double *steering_deg, double *accelerator,
                           double *brake, double *road_mu)
{
    double *outputs[6] = {
        duration_s, initial_speed_kph, steering_deg,
        accelerator, brake, road_mu
    };
    const double defaults[6] = {10.0, 40.0, 2.0, 0.35, 0.0, 0.95};
    int i;

    if (argc < 1 || argc > 7) return 0;
    for (i = 0; i < 6; ++i) {
        if (outputs[i] == NULL) return 0;
        if (i + 1 < argc) {
            if (!parse_finite_double(argv[i + 1], outputs[i])) return 0;
        } else {
            *outputs[i] = defaults[i];
        }
    }

    return isfinite(*duration_s) && *duration_s >= 0.01 && *duration_s <= 120.0 &&
           isfinite(*initial_speed_kph) && *initial_speed_kph >= 0.0 && *initial_speed_kph <= 250.0 &&
           isfinite(*steering_deg) && fabs(*steering_deg) <= 35.0 &&
           isfinite(*accelerator) && *accelerator >= 0.0 && *accelerator <= 1.0 &&
           isfinite(*brake) && *brake >= 0.0 && *brake <= 1.0 &&
           isfinite(*road_mu) && *road_mu >= 0.05 && *road_mu <= 1.5;
}

int main(int argc, char **argv)
{
    vehicle_motion_system_t system;
    vehicle_motion_input_t input;
    vehicle_motion_telemetry_t telemetry;
    double duration_s, initial_speed_kph, steering_deg, accelerator, brake, road_mu;
    double elapsed = 0.0;
    double speed_kph;
    unsigned long rows = 0ul;
    int rc;

    if (!parse_arguments(argc, argv, &duration_s, &initial_speed_kph,
                         &steering_deg, &accelerator, &brake, &road_mu)) {
        fprintf(stderr,
          "Usage: vehicle_motion_system [duration_s 0.01..120] [initial_speed_kph 0..250] [steering_deg -35..35] [accelerator_0_1 0..1] [brake_0_1 0..1] [road_mu 0.05..1.5]\n");
        return 2;
    }

    memset(&telemetry, 0, sizeof(telemetry));
    rc = vehicle_motion_system_init(&system, initial_speed_kph / 3.6);
    if (rc != 0) {
        fprintf(stderr, "ERROR: integrated vehicle-motion system init failed (%d)\n", rc);
        return 3;
    }
    vehicle_motion_input_default(&input, &system.vehicle_params);
    input.steering_angle_rad = steering_deg * EV14_DEG_TO_RAD;
    input.steering_target_angle_rad = input.steering_angle_rad;
    input.accelerator_0_1 = accelerator;
    input.brake_0_1 = brake;
    input.road_friction = road_mu;

    vehicle_motion_telemetry_write_header(stdout);
    while (elapsed + 0.5 * 0.010 < duration_s) {
        rc = vehicle_motion_system_step(&system, &input, 0.010, &telemetry);
        if (rc != 0) {
            fprintf(stderr, "ERROR: integrated simulation failed at t=%.3f s (code %d)\n",
                    elapsed, rc);
            return 4;
        }
        if (vehicle_motion_telemetry_write_row(stdout, &telemetry) != 0) {
            fprintf(stderr, "ERROR: telemetry write failed at sequence %u\n", telemetry.sequence);
            return 5;
        }
        elapsed += 0.010;
        ++rows;
    }
    speed_kph = hypot(system.vehicle_state.u_mps, system.vehicle_state.v_mps) * 3.6;
    fprintf(stderr,
      "Completed %.3f s (%lu control rows, %lu physics steps), speed=%.3f km/h, SOC=%.3f%%, pack_T=%.3f C, mode=%s, integrity=0x%08x\n",
      elapsed, rows, rows * 10ul, speed_kph,
      system.powertrain_state.soc_0_1 * 100.0,
      system.powertrain_state.battery_temperature_c,
      ev14_supervisor_mode_name(system.mode), telemetry.integrity.immediate_flags |
      telemetry.integrity.persistent_flags);
    return 0;
}
