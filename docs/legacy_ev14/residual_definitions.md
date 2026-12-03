# EV14 residual definitions — source-traced

**Baseline:** QNX EV Powertrain & Vehicle Motion Supervisor v0.4.4 source snapshot in branch `feature/qnx-integrity-c` (ZIP commit `c7c97327ef314b4434ab37b23e5acbd49e60ae5d`).

**Primary implementation:** `src/ev14_supervisor.c`, `ev14_supervisor_update()`.

These are the EV14 integrated-system equations. Do not substitute similarly named equations from the legacy `src/evps_integrity.c` implementation.

## Sign and unit conventions

| Residual | Implemented equation | Unit | Positive value means |
|---|---|---|---|
| `thermal_residual_C` | `T_reported - T_observer_updated` | degC | Reported temperature exceeds observer estimate. |
| `voltage_residual_V` | `V_measured - (OCV(SOC) - I * R_observer)` | V | Measured voltage exceeds observer-model expectation. |
| `terminal_power_residual_W` | `P_terminal - (V_terminal * I_terminal)` | W | Reported terminal power exceeds voltage-current product. |
| `conversion_residual_W` | `P_terminal - P_expected_DC` | W | Terminal power exceeds motor/auxiliary expected DC power. |
| `soc_current_residual` | `(SOC_k - SOC_previous) - (-I * dt / (capacity_Ah * 3600))` | SOC fraction | Observed SOC rose more (or fell less) than the current-based expectation. |

## 1. Thermal residual

Source: `src/ev14_supervisor.c:70-79`.

The observer resistance is deliberately offset from the plant parameters:

```text
R_observer = (R25 * 1.05) *
             (1 + alpha_R * 0.97 * (T_observer - 25))
C_observer = C_thermal * 1.0333333333333333
UA_observer = UA * 0.95
heat = I^2 * R_observer
T_observer_next = T_observer +
    (heat - UA_observer * (T_observer - T_ambient)) * dt / C_observer
thermal_residual = T_reported - T_observer_next
```

The observer is stateful: the next sample starts from the previous observer temperature. The residual itself is calculated directly; no moving-average smoothing is applied in this function.

The reported sensor temperature is synthesized in `src/vehicle_motion_system.c:190-193`:

```text
T_reported = T_plant_true + 0.025 * sin(sequence * 0.37)
```

The plant truth is deliberately absent from `ev14_supervisor_sample_t` (`common/ev14_supervisor.h:40-51`).

## 2. Voltage residual

Source: `src/ev14_supervisor.c:80-82`.

```text
V_expected = OCV(SOC_fraction) - I * R_observer
voltage_residual = V_measured - V_expected
```

`OCV(SOC_fraction)` is obtained from `ev14_powertrain_ocv_from_soc()` using the parameter register's piecewise-linear SOC/OCV table. Current is signed positive for discharge and negative for charge (`common/ev14_powertrain.h:96`).

## 3. Terminal-power residual

Source: `src/ev14_supervisor.c:83-84`.

```text
terminal_power_residual = P_terminal - (V_measured * I_measured)
```

Power and current use the powertrain convention: positive discharge, negative charge (`common/ev14_powertrain.h:96-97`).

## 4. Conversion residual

Source: `src/ev14_supervisor.c:85-97`.

For nonnegative mechanical shaft power, expected DC power is mechanical power divided by drive efficiency. For negative shaft power, the code replaces that term with mechanical power multiplied by the corresponding regenerative efficiency:

```text
P_front_DC = P_front_mech / eta_front_drive     if P_front_mech >= 0
P_front_DC = P_front_mech * eta_front_regen     if P_front_mech < 0

P_rear_DC = P_rear_mech / eta_rear_drive        if P_rear_mech >= 0
P_rear_DC = P_rear_mech * eta_rear_regen        if P_rear_mech < 0

P_expected_DC = P_front_DC + P_rear_DC + P_auxiliary
conversion_residual = P_terminal - P_expected_DC
```

Front and rear use separate drive and regenerative efficiencies. Do not replace these with a single common efficiency.

## 5. SOC-current residual

Source: `src/ev14_supervisor.c:99-103`.

```text
expected_SOC_delta = -I * dt / (capacity_Ah * 3600)
observed_SOC_delta = SOC_current - SOC_previous
soc_current_residual = observed_SOC_delta - expected_SOC_delta
```

**Unit:** SOC fraction (dimensionless), not percentage points. Multiply by 100 to express percentage points.

**First-sample caveat:** the code only calculates this residual after the observer has already been initialized. On the first sample, the report was zero-initialised and the residual remains 0. Treat that first value as unavailable for feature creation rather than as an actual zero-error observation.

## Thresholds and persistence

Source: `src/ev14_supervisor.c:6-11, 105-127`.

| Residual | Immediate threshold | Persistence |
|---|---:|---|
| Thermal | `abs(residual) > 1.0 degC` | 3 consecutive exceedances |
| Voltage | `abs(residual) > 5.0 V` | 3 consecutive exceedances |
| Terminal power | `abs(residual) > 250 W` | 3 consecutive exceedances |
| Conversion | `abs(residual) > 2500 W` | 3 consecutive exceedances |
| SOC-current | `abs(residual) > 0.000005` SOC fraction | 3 consecutive exceedances |

Immediate bits are recomputed per successful update. A residual's persistence counter increments while the threshold is exceeded and resets to zero as soon as it is not exceeded. The persistent bit is set when the counter reaches three; it is therefore a consecutive-sample persistence condition, not an indefinitely latched historical alarm. Observer-invalid is propagated into both immediate and persistent masks when the observer-validity check fails.

## Reference control rate

The integrated executable defines `MOTION_CONTROL_DT_S` as `0.010` s in `src/vehicle_motion_system.c:7`. The step API accepts a `control_dt` argument, and the supervisor sample receives that value (`src/vehicle_motion_system.c:54-72`). The provided reference telemetry is 100 Hz, but the Python pipeline should still verify timestamp intervals for each dataset.

## Source locations

- `common/ev14_supervisor.h:40-64` — observer sample and report structures.
- `src/vehicle_motion_system.c:54-72` — construction of the supervisor sample.
- `src/vehicle_motion_system.c:190-218` — sensor-temperature generation and telemetry snapshot assignment.
- `src/vehicle_motion_system.c:241-289` — CSV header and row serialization.
- `common/ev14_powertrain.h:96-103` — battery current/power sign comments and related fields.

## Important interpretation boundary

A residual is a model-versus-signal consistency measure, not a standalone diagnosis or calibrated fault probability. Thresholds above are the deterministic supervisor's implemented thresholds. JEV risk rules must be reviewed separately and should not automatically copy these thresholds as risk severity boundaries.
