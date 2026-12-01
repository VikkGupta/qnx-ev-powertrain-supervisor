#include "vehicle_motion_system.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double parse_or_default(const char *arg, double fallback)
{
    char *end = NULL;
    double value;
    if (arg == NULL) return fallback;
    value = strtod(arg, &end);
    if (end == arg || *end != '\0' || !isfinite(value)) return fallback;
    return value;
}

int main(int argc, char **argv)
{
    vehicle_motion_system_t system;
    vehicle_motion_input_t input;
    vehicle_motion_telemetry_t telemetry;
    double duration_s = (argc > 1) ? parse_or_default(argv[1], 10.0) : 10.0;
    double initial_speed_kph = (argc > 2) ? parse_or_default(argv[2], 40.0) : 40.0;
    double steering_deg = (argc > 3) ? parse_or_default(argv[3], 2.0) : 2.0;
    double accelerator = (argc > 4) ? parse_or_default(argv[4], 0.35) : 0.35;
    double brake = (argc > 5) ? parse_or_default(argv[5], 0.0) : 0.0;
    double road_mu = (argc > 6) ? parse_or_default(argv[6], 0.95) : 0.95;
    double elapsed = 0.0;
    double speed_kph;
    unsigned long rows = 0ul;
    int rc;

    if (duration_s <= 0.0 || duration_s > 120.0 || initial_speed_kph < 0.0 ||
        accelerator < 0.0 || accelerator > 1.0 || brake < 0.0 || brake > 1.0 ||
        road_mu <= 0.0 || road_mu > 1.5 || fabs(steering_deg) > 35.0) {
        fprintf(stderr,
          "Usage: vehicle_motion_system [duration_s<=120] [initial_speed_kph] [steering_deg] [accelerator_0_1] [brake_0_1] [road_mu]\n");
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
