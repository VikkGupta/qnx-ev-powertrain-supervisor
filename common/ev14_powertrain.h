#ifndef EV14_POWERTRAIN_H
#define EV14_POWERTRAIN_H

#include <stdint.h>
#include "ev14_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * EV14 powertrain / battery parameter set. Values are kept consistent with
 * parameters/Nominal_AWD_EV_14DOF_Parameters_v0.1.json. The legacy EVPS v0.4
 * 330-380 V battery model is intentionally not used by this integrated path.
 */
typedef struct {
    double pack_nominal_voltage_v;
    double ocv_0_v;
    double ocv_50_v;
    double ocv_100_v;
    double capacity_ah;
    double resistance_25c_ohm;
    double resistance_temp_coeff_per_k;
    double max_discharge_current_a;
    double max_charge_current_a;
    double max_discharge_power_w;
    double max_charge_power_w;
    double thermal_capacity_j_per_k;
    double cooling_ua_w_per_k;
    double initial_temperature_c;
    double ambient_temperature_c;
    double initial_soc_0_1;
    double min_soc_0_1;
    double max_soc_0_1;
    double thermal_derate_start_c;
    double thermal_safe_c;
    double auxiliary_power_w;

    double front_peak_power_w;
    double front_continuous_power_w;
    double front_peak_torque_nm;
    double front_regen_torque_nm;
    double front_max_speed_radps;
    double front_gear_ratio;
    double front_gear_efficiency;
    double front_motor_efficiency;
    double front_regen_efficiency;

    double rear_peak_power_w;
    double rear_continuous_power_w;
    double rear_peak_torque_nm;
    double rear_regen_torque_nm;
    double rear_max_speed_radps;
    double rear_gear_ratio;
    double rear_gear_efficiency;
    double rear_motor_efficiency;
    double rear_regen_efficiency;

    double front_brake_max_nm;
    double rear_brake_max_nm;
    double front_brake_bias;
    double brake_actuator_tau_s;
    double brake_torque_slew_nmps;
} ev14_powertrain_params_t;

typedef struct {
    double soc_0_1;
    double battery_temperature_c;
    double previous_brake_torque_nm[EV14_WHEEL_COUNT];
} ev14_powertrain_state_t;

enum {
    EV14_PT_LIMIT_NONE = 0u,
    EV14_PT_LIMIT_MOTOR_TORQUE = 1u << 0,
    EV14_PT_LIMIT_MOTOR_POWER = 1u << 1,
    EV14_PT_LIMIT_PACK_DISCHARGE = 1u << 2,
    EV14_PT_LIMIT_PACK_CHARGE = 1u << 3,
    EV14_PT_LIMIT_CURRENT = 1u << 4,
    EV14_PT_LIMIT_SOC = 1u << 5,
    EV14_PT_LIMIT_THERMAL = 1u << 6,
    EV14_PT_LIMIT_MOTOR_SPEED = 1u << 7,
    EV14_PT_LIMIT_BRAKE_CAP = 1u << 8
};

typedef struct {
    double requested_front_motor_torque_nm;
    double requested_rear_motor_torque_nm;
    double applied_front_motor_torque_nm;
    double applied_rear_motor_torque_nm;
    double front_motor_speed_radps;
    double rear_motor_speed_radps;
    double front_motor_mechanical_power_w;
    double rear_motor_mechanical_power_w;
    double battery_ocv_v;
    double battery_voltage_v;
    double battery_current_a;              /* Positive discharge, negative charge. */
    double battery_terminal_power_w;       /* Positive discharge, negative charge. */
    double battery_internal_loss_w;
    double battery_resistance_ohm;
    double battery_discharge_limit_w;
    double battery_charge_limit_w;
    double battery_temperature_c;
    double battery_soc_0_1;
    double front_friction_brake_torque_nm[EV14_WHEEL_COUNT]; /* FL,FR,RL,RR */
    double actual_regen_wheel_torque_nm;
    uint32_t limit_flags;
} ev14_powertrain_output_t;

void ev14_powertrain_params_default(ev14_powertrain_params_t *params);
void ev14_powertrain_state_init(ev14_powertrain_state_t *state,
                                const ev14_powertrain_params_t *params);
int ev14_powertrain_params_validate(const ev14_powertrain_params_t *params);
double ev14_powertrain_ocv_from_soc(const ev14_powertrain_params_t *params,
                                    double soc_0_1);
double ev14_powertrain_resistance(const ev14_powertrain_params_t *params,
                                  double temperature_c);
int ev14_powertrain_solve_terminal_power(double terminal_power_w,
                                         double ocv_v,
                                         double resistance_ohm,
                                         double *current_a_out,
                                         double *terminal_voltage_v_out);

/*
 * One 10 ms control update. Inputs are accelerator/brake fractions and motor
 * shaft speeds. Outputs are motor-shaft torque commands and four wheel brake
 * torques for the EV14 plant. The vehicle model applies gear ratios and gear
 * efficiencies when converting shaft torque to wheel torque.
 */
int ev14_powertrain_step(const ev14_powertrain_params_t *params,
                         ev14_powertrain_state_t *state,
                         double dt_s,
                         double accelerator_0_1,
                         double brake_0_1,
                         double front_motor_speed_radps,
                         double rear_motor_speed_radps,
                         ev14_powertrain_output_t *output);

#ifdef __cplusplus
}
#endif
#endif
