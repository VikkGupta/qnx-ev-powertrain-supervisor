# Cross-domain integrity engine — v0.4

## Purpose

v0.4 adds an independent diagnostic calculation inside the existing `vehicle_supervisor` process. The monitor asks whether the sensor-visible values are mutually consistent with several simplified physical relationships. It does not yet isolate a fault source conclusively, estimate calibrated probabilities, modify the torque envelope, or control the plant.

## Information boundary

The observer receives only `evps_measurement_t` fields delivered over QNX IPC:

- SOC
- terminal voltage and current
- reported battery temperature
- terminal electrical power
- motor mechanical power
- logical sample interval and sequence number

The plant's true battery temperature, true resistance, and internal-loss bookkeeping are not passed to this module. The plant may print ground truth in its evaluator-side run log, but that output is not part of the supervisor input.

## Independent thermal state observer

The plant's v0.3 nominal parameters are:

| Parameter | Plant |
|---|---:|
| `R0` at 25 C | 55.0 mOhm |
| Temperature coefficient | 0.008 per C |
| Thermal capacity | 350 kJ/K |
| Cooling coefficient | 80 W/K |

The v0.4 supervisor observer intentionally uses a separate approximate parameter set:

| Parameter | Observer |
|---|---:|
| `R0` at 25 C | 57.75 mOhm |
| Temperature coefficient | 0.0065 per C |
| Thermal capacity | 385 kJ/K |
| Cooling coefficient | 72 W/K |
| Initial temperature | 25 C |

For each new valid sample, the observer advances:

`R_obs = R25_obs * (1 + alpha_obs * (T_hat - T_amb))`

`Qdot_obs = I_meas^2 * R_obs`

`Qdot_cool = h_obs * (T_hat - T_amb)`

`T_hat[k] = T_hat[k-1] + ((Qdot_obs - Qdot_cool) / C_obs) * dt`

The independent observer is deliberately not initialised from the reported battery temperature. Doing that would make a constant temperature sensor offset invisible. v0.4 assumes the nominal experiment begins at the documented 25 C initial condition; non-ambient initial conditions need a separate initialisation/calibration design.

## Residual definitions

Residual signs are preserved so later diagnostics can use direction as well as magnitude.

### 1. Thermal residual

`r_T = T_reported - T_hat`

A negative residual means the reported sensor temperature is below the independent observer estimate. The initial threshold is `|r_T| > 1.0 C`.

### 2. Battery voltage-model residual

`OCV_hat = OCV(SOC_measured)`

`V_hat = OCV_hat - I_measured * R_obs(T_hat)`

`r_V = V_terminal_measured - V_hat`

The initial threshold is `|r_V| > 1.5 V`. This residual is sensitive to current magnitude and model parameter mismatch; it must be calibrated before being used for fault isolation.

### 3. Terminal-power channel consistency

`r_Pterminal = P_terminal_reported - V_terminal_measured * I_measured`

The initial threshold is `|r_Pterminal| > 100 W`. In this simulator, `P_terminal_reported` is constructed from `V*I`; therefore this is a message/channel consistency check, not an independent sensor redundancy claim.

### 4. Motor/battery power-conversion residual

`r_Pconversion = P_motor_mechanical_measured - eta_motor_inverter * P_terminal_measured`

The initial threshold is `|r_Pconversion| > 750 W`. This tests the configured energy-flow relationship. The present plant generates the channels from the same model, so later validation must introduce independent channel perturbations before claiming sensor fault isolation.

### 5. SOC/current coulomb-counting residual

`delta_SOC_measured = SOC[k] - SOC[k-1]`

`delta_SOC_predicted = -I_measured[k] * dt / (3600 * Q_Ah)`

`r_SOC = delta_SOC_measured - delta_SOC_predicted`

The current sample in this simulator corresponds to the preceding plant integration interval. A real implementation must align current integration, timestamps, filtering and SOC estimator semantics explicitly. The initial threshold is `|r_SOC| > 5e-6` SOC fraction.

## Persistence and flags

A residual is marked immediate when its absolute value exceeds its threshold. A residual becomes persistent after three consecutive exceedances. A subsequent in-band sample resets that residual's persistence counter. Any sequence gap is flagged and the observer skips temporal extrapolation for that interval.

| Flag | Meaning |
|---|---|
| `EVPS_INTEGRITY_THERMAL_RESIDUAL` | Thermal sensor/observer disagreement |
| `EVPS_INTEGRITY_VOLTAGE_MODEL` | Thevenin voltage relationship disagreement |
| `EVPS_INTEGRITY_TERMINAL_POWER` | `P_terminal` vs `V*I` channel disagreement |
| `EVPS_INTEGRITY_POWER_CONVERSION` | Mechanical/DC power relationship disagreement |
| `EVPS_INTEGRITY_SOC_CURRENT` | SOC/current integration disagreement |
| `EVPS_INTEGRITY_SEQUENCE_GAP` | Non-consecutive or out-of-order sample sequence |
| `EVPS_INTEGRITY_INVALID_SAMPLE` | Measurement failed basic validity checks |
| `EVPS_INTEGRITY_OBSERVER_INVALID` | Observer update could not be completed |

Three consecutive samples at 10 ms represent 30 ms of logical simulation time. The current unpaced application does not guarantee 30 ms of wall-clock response.

## Control authority

**Diagnostic-only in v0.4.** Residuals are returned in the supervisor reply and emitted in telemetry. They do not set `EVPS_MODE_DEGRADED`, set SAFE, or change permitted torque. This separation is intentional: thresholds and fault signatures must be measured against nominal noise and controlled fault injections before they are permitted to alter control behaviour.

## What v0.4 does not prove

- It does not prove that the residual bank can reliably isolate real-world battery faults.
- It does not estimate statistically calibrated fault probabilities or confidence.
- It does not demonstrate a sensor-bias experiment on the QNX target.
- It does not claim that every residual is an independent physical measurement.
- It does not provide production battery protection or a certified safety function.
