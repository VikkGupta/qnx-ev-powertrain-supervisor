#include "ev14_model.h"

#include <stdio.h>
#include <stdlib.h>

static double parse_or_default(const char *arg, double fallback)
{
    char *end = NULL;
    double value;
    if (arg == NULL) return fallback;
    value = strtod(arg, &end);
    return (end == arg || *end != '\0') ? fallback : value;
}

int main(int argc, char **argv)
{
    ev14_params_t params;
    ev14_state_t state;
    ev14_input_t input;
    ev14_output_t output;
    double duration_s = (argc > 1) ? parse_or_default(argv[1], 5.0) : 5.0;
    double initial_speed_kph = (argc > 2) ? parse_or_default(argv[2], 40.0) : 40.0;
    double steering_deg = (argc > 3) ? parse_or_default(argv[3], 0.0) : 0.0;
    double front_torque = (argc > 4) ? parse_or_default(argv[4], 0.0) : 0.0;
    double rear_torque = (argc > 5) ? parse_or_default(argv[5], 0.0) : 0.0;
    double time_s = 0.0;
    unsigned long step = 0;
    int rc;

    if (duration_s <= 0.0 || duration_s > 60.0 || initial_speed_kph < 0.0) {
        fprintf(stderr, "Usage: vehicle_dynamics_14dof [duration_s<=60] [initial_speed_kph] [steering_deg] [front_motor_Nm] [rear_motor_Nm]\n");
        return 2;
    }
    ev14_params_default(&params);
    if (!ev14_params_validate(&params)) {
        fprintf(stderr, "ERROR: nominal EV14 parameter set failed validation\n");
        return 3;
    }
    ev14_state_zero(&state, initial_speed_kph / 3.6, &params);
    ev14_input_default(&input, &params);
    input.steering_angle_rad = steering_deg * EV14_DEG_TO_RAD;
    input.front_motor_torque_Nm = front_torque;
    input.rear_motor_torque_Nm = rear_torque;

    printf("# EV14 14-DOF nominal AWD sedan simulation; illustrative parameter set\n");
    printf("# t_s,x_m,y_m,vx_mps,vy_mps,roll_deg,pitch_deg,yaw_deg,yaw_rate_degps,FL_Fz_N,FR_Fz_N,RL_Fz_N,RR_Fz_N\n");
    while (time_s + 0.5 * params.integration_step_s < duration_s) {
        rc = ev14_step_rk4(&params, &state, &input, params.integration_step_s, &output);
        if (rc != 0) {
            fprintf(stderr, "ERROR: EV14 integration failed at t=%.6f s (code %d)\n", time_s, rc);
            return 4;
        }
        time_s += params.integration_step_s;
        ++step;
        if ((step % 10ul) == 0ul) {
            printf("%.3f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.3f,%.3f,%.3f,%.3f\n",
                   time_s, state.x_m, state.y_m, state.u_mps, state.v_mps,
                   state.roll_rad / EV14_DEG_TO_RAD, state.pitch_rad / EV14_DEG_TO_RAD,
                   state.yaw_rad / EV14_DEG_TO_RAD, state.r_radps / EV14_DEG_TO_RAD,
                   output.tire_normal_load_N[0], output.tire_normal_load_N[1],
                   output.tire_normal_load_N[2], output.tire_normal_load_N[3]);
        }
    }
    fprintf(stderr, "Completed %.3f s (%lu integration steps), speed=%.3f m/s, yaw_rate=%.3f deg/s\n",
            time_s, step, state.u_mps, state.r_radps / EV14_DEG_TO_RAD);
    return 0;
}
