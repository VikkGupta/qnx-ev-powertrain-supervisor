# Interface contract — v0.4 / protocol version 3

## Compatibility

`EVPS_PROTOCOL_VERSION` is 3. The supervisor reply gained an integrity report, changing its size. Rebuild and deploy all three v0.4 applications together. Do not mix v0.2, v0.3 and v0.4 binaries or processes.

All message headers include fixed-width type, version, sequence, monotonic timestamp, structure size and source ID fields. Existing message types remain:

- `EVPS_MSG_LIMITS_REQUEST`
- `EVPS_MSG_LIMITS_REPLY`
- `EVPS_MSG_SUPERVISOR_REQ`
- `EVPS_MSG_SUPERVISOR_REP`
- `EVPS_MSG_TORQUE_ACCEPT_REQUEST`
- `EVPS_MSG_TORQUE_ACCEPT_REPLY`

## Sensor-visible measurement fields

| Field | Unit | Meaning |
|---|---|---|
| `dt_s` | s | Logical integration interval |
| `vehicle_speed_mps` | m/s | Vehicle speed |
| `accelerator_0_1` | fraction | Driver accelerator request |
| `brake_0_1` | fraction | Brake request |
| `battery_soc_0_1` | fraction | Reported SOC |
| `battery_voltage_v` | V | Battery terminal voltage |
| `battery_current_a` | A | Positive means discharge |
| `battery_terminal_power_w` | W | Positive means discharge; nominally `V*I` |
| `battery_temperature_reported_c` | C | Temperature sensor value |
| `motor_speed_rad_s` | rad/s | Motor speed |
| `motor_mechanical_power_w` | W | Positive propulsion shaft power |
| `motor_temperature_c` | C | Motor temperature sensor value |
| `requested_motor_torque_nm` | Nm | Positive propulsion torque request |

No plant ground-truth temperature or internal loss field is present in `evps_measurement_t`.

## Supervisor reply additions

`evps_supervisor_reply_t` retains the existing command and operating mode fields and adds `evps_integrity_report_t`:

| Field | Unit | Meaning |
|---|---|---|
| `estimated_battery_temperature_c` | C | Supervisor's independent observer state |
| `thermal_residual_c` | C | Reported temperature minus observer estimate |
| `voltage_model_residual_v` | V | Measured terminal voltage minus predicted terminal voltage |
| `terminal_power_residual_w` | W | Reported terminal power minus measured `V*I` |
| `power_conversion_residual_w` | W | Measured motor power minus `eta * terminal power` |
| `soc_current_residual_0_1` | fraction | Measured SOC delta minus coulomb-counted SOC delta |
| `immediate_flags` | bitmask | Threshold exceedances in the current sample |
| `persistent_flags` | bitmask | Residuals over threshold for three consecutive samples |
| `observer_valid` | 0/1 | Observer update status |
| `sample_sequence` | count | Sequence of the processed sample |

## Diagnostic flags

| Bit | Name | Meaning |
|---:|---|---|
| 0 | `EVPS_INTEGRITY_THERMAL_RESIDUAL` | Thermal sensor/observer disagreement |
| 1 | `EVPS_INTEGRITY_VOLTAGE_MODEL` | Thevenin voltage relationship disagreement |
| 2 | `EVPS_INTEGRITY_TERMINAL_POWER` | `P_terminal` vs `V*I` disagreement |
| 3 | `EVPS_INTEGRITY_POWER_CONVERSION` | Mechanical/DC power relationship disagreement |
| 4 | `EVPS_INTEGRITY_SOC_CURRENT` | SOC/current integration disagreement |
| 5 | `EVPS_INTEGRITY_SEQUENCE_GAP` | Non-consecutive/out-of-order sample sequence |
| 6 | `EVPS_INTEGRITY_INVALID_SAMPLE` | Measurement failed basic validity checks |
| 7 | `EVPS_INTEGRITY_OBSERVER_INVALID` | Observer update could not be completed |

## Control authority

In v0.4 the residual report is diagnostic-only. It does not change `mode`, `fault_flags`, or `permitted_torque_nm`. The existing deterministic range checks and local torque acceptance remain authoritative. Any future use of residual flags to derate or inhibit torque requires dedicated fault-injection tests and explicit acceptance criteria.
