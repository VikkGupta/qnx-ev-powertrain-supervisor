#ifndef EVPS_MODEL_H
#define EVPS_MODEL_H

/*
 * Shared plant and powertrain-limits physical-model assumptions for EVPS v0.4.
 * These are illustrative full-pack / vehicle parameters, not calibration data
 * for a production vehicle. Keep power-flow assumptions in this one header so
 * the plant and the limits controller cannot silently use different values.
 */

#define EVPS_MAX_MOTOR_TORQUE_NM                 220.0f
#define EVPS_MAX_BATTERY_POWER_W               65000.0f /* battery terminal output */
#define EVPS_MOTOR_INVERTER_EFFICIENCY             0.88f
#define EVPS_DRIVETRAIN_EFFICIENCY                 0.95f
#define EVPS_MIN_SPEED_FOR_POWER_LIMIT_RAD_S      25.0f

/* Battery equivalent-pack model. */
#define EVPS_BATTERY_CAPACITY_AH                 180.0f
#define EVPS_BATTERY_OCV_EMPTY_V                 330.0f
#define EVPS_BATTERY_OCV_FULL_V                  380.0f
#define EVPS_BATTERY_R0_AT_25C_OHM                 0.055f
#define EVPS_BATTERY_R_TEMP_COEFF_PER_C             0.008f
#define EVPS_BATTERY_THERMAL_CAPACITY_J_PER_K  350000.0f
#define EVPS_BATTERY_COOLING_W_PER_K                80.0f
#define EVPS_BATTERY_AMBIENT_TEMP_C                 25.0f

/* Simple vehicle model. */
#define EVPS_VEHICLE_MASS_KG                     1800.0f
#define EVPS_GRAVITY_M_PER_S2                       9.81f
#define EVPS_ROLLING_RESISTANCE_COEFF               0.012f
#define EVPS_DRAG_AREA_M2                            0.65f
#define EVPS_AIR_DENSITY_KG_PER_M3                   1.225f
#define EVPS_WHEEL_RADIUS_M                          0.31f
#define EVPS_FINAL_DRIVE_RATIO                       9.0f

/* Simple lumped motor thermal model, retained from v0.2. */
#define EVPS_MOTOR_HEAT_COEFF_W_PER_NM2              0.0008f
#define EVPS_MOTOR_COOLING_COEFF_PER_S               0.08f

/* Returns the linear open-circuit-voltage approximation at the given SOC. */
float evps_battery_ocv_from_soc(float soc_0_1);

/* Returns the temperature-dependent series resistance R0. */
float evps_battery_resistance_from_temperature(float temperature_c);

/* Motor shaft mechanical power: Pm = Tm * omega_m (positive propulsion only). */
float evps_motor_mechanical_power_w(float torque_nm, float motor_speed_rad_s);

/* Battery DC-terminal demand for a given motor shaft power. */
float evps_battery_terminal_power_from_motor_power(float motor_mechanical_power_w);

/* Battery terminal-power limit converted into a motor torque limit. */
float evps_motor_torque_limit_from_battery_power(float battery_terminal_power_limit_w,
                                                  float motor_speed_rad_s);

/*
 * Solve the first-order Thevenin relation:
 *   Vt = OCV - I*R0
 *   Pterminal = Vt*I
 * Uses the physically relevant low-current root. Returns 0 on success.
 */
int evps_battery_solve_terminal_power(float terminal_power_w,
                                      float open_circuit_voltage_v,
                                      float resistance_ohm,
                                      float *current_a_out,
                                      float *terminal_voltage_v_out);

/* Advance the lumped battery thermal state by one logical time step. */
int evps_battery_thermal_step(float previous_temperature_c,
                              float current_a,
                              float resistance_ohm,
                              float dt_s,
                              float *next_temperature_c_out);

#endif /* EVPS_MODEL_H */
