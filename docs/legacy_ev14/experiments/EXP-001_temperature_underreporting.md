# EXP-001 — Battery Temperature Sensor Under-Reporting

**Project:** QNX EV Powertrain Supervisor — JEV Python Advisory Pipeline  
**Experiment ID:** `EXP-001`  
**Date:** 1 December 2026  
**Status:** Completed — host-side synthetic experiment  
**Owner:** Member B (Python / telemetry / JEV)

---

## 1. Objective

Evaluate whether the current Python telemetry and feature-processing pipeline can preserve and expose a deliberately injected battery-temperature sensor under-reporting condition.

The experiment compares an unchanged nominal reference dataset with a synthetic dataset in which the reported battery temperature is biased downward for a defined interval.

This is a **Python data-level fault-injection experiment**. It does not modify the C vehicle-physics model or represent a physical sensor fault injected into a real vehicle.

## 2. Source dataset and scenario configuration

| Item | Value |
|---|---|
| Source dataset | `v044_host_reference.csv` |
| Source schema version | 1 |
| Source records | 300 |
| Source telemetry columns | 66 |
| Nominal sampling interval | 0.01 s (100 Hz) |
| Nominal scenario ID | `SYN-NOM-001` |
| Fault scenario ID | `SYN-TEMP-UNDER-001` |
| Fault type | Negative bias / under-reporting on reported battery temperature |
| Affected signal | `battery_temp_reported_C` |
| Bias | -2.0 °C |
| Fault interval | `1.00 <= t < 2.00 s` |
| Affected records | 100 |
| Evaluation-only reference signal | `battery_temp_true_C` |

The nominal output is an unchanged copy of the reference telemetry. The faulted output applies the -2.0 °C bias only during the configured interval. The true simulated battery temperature is retained unchanged as an evaluation-only reference. It is not a JEV model input.

Generated files:

```text
results/synthetic_scenarios/
├── nominal/
│   ├── v044_nominal.csv
│   └── v044_nominal_features.json
├── temperature_sensor_underreport/
│   ├── v044_temp_sensor_underreport.csv
│   └── v044_temp_sensor_underreport_features.json
└── scenario_manifest.json
```

Comparison plots:

```text
results/synthetic_scenarios/comparison_plots/
├── reported_temperature_comparison.png
├── thermal_residual_comparison.png
├── absolute_thermal_residual_comparison.png
└── rolling_thermal_residual_comparison.png
```

## 3. Processing and verification

The generated nominal and faulted CSV datasets were each processed using the scenario feature-processing script.

For each dataset:
- 300 records were loaded;
- all 11 currently implemented features were generated;
- seven point-wise features were valid for 300/300 records;
- the thermal residual rate was valid for 299/300 records because the first sample has no preceding sample;
- each of the three 100-sample rolling features was valid for 201/300 records because a complete 100-sample window is required.

The synthetic-scenario test suite reported **8 passed**. The previously established combined Python test suite reported **29 passed** before this experiment's segmented comparison and plotting scripts were added. These counts refer to the test runs captured during this work; rerun the full suite before the next release checkpoint.

## 4. Thermal residual definition

The source-defined thermal residual used in this experiment is:

`thermal_residual_C = battery_temp_reported_C - observer_temp_C`

The fault changes the reported temperature but leaves the true simulated temperature and observer estimate unchanged in the generated dataset. Therefore, the residual becomes approximately -2 °C during the injection interval.

The absolute thermal residual feature is:

`absolute_thermal_residual_C = abs(thermal_residual_C)`

It expresses the magnitude of the disagreement but discards its direction. The signed residual must therefore be retained as evidence when distinguishing under-reporting from over-reporting.

## 5. Results

### 5.1 Raw signals — before, during and after the fault

Means below are calculated over the indicated time segments. The end of each segment is exclusive.

| Segment | Signal | Nominal mean | Faulted mean |
|---|---|---:|---:|
| Before, 0.00–1.00 s | Reported temperature (°C) | 25.000463 | 25.000463 |
| | True temperature (°C) | 25.000224 | 25.000224 |
| | Observer temperature (°C) | 25.000227 | 25.000227 |
| | Thermal residual (°C) | 0.000236 | 0.000236 |
| Fault active, 1.00–2.00 s | Reported temperature (°C) | 25.001209 | 23.001209 |
| | True temperature (°C) | 25.000770 | 25.000770 |
| | Observer temperature (°C) | 25.000782 | 25.000782 |
| | Thermal residual (°C) | 0.000427 | -1.999573 |
| After, 2.00–3.01 s | Reported temperature (°C) | 25.001710 | 25.001710 |
| | True temperature (°C) | 25.001493 | 25.001493 |
| | Observer temperature (°C) | 25.001517 | 25.001517 |
| | Thermal residual (°C) | 0.000193 | 0.000193 |

The full-run mean reported temperature is 25.001131 °C in the nominal dataset and 24.334465 °C in the faulted dataset. The difference is approximately -0.6667 °C because 100 of the 300 records are shifted by -2.0 °C.

### 5.2 Engineered features during the fault interval

| Feature | Nominal mean | Faulted mean |
|---|---:|---:|
| Absolute thermal residual (°C) | 0.015787 | 1.999573 |
| Thermal residual rate (°C/s) | -0.002605 | -2.002605 |
| 100-sample rolling mean absolute thermal residual (°C) | 0.015914 | 1.017581 |
| 100-sample rolling maximum absolute thermal residual (°C) | 0.024971 | 2.023597 |

### 5.3 Engineered features after fault removal

| Feature | Nominal mean | Faulted mean |
|---|---:|---:|
| Absolute thermal residual (°C) | 0.015856 | 0.015856 |
| Thermal residual rate (°C/s) | 0.002859 | 1.983057 |
| 100-sample rolling mean absolute thermal residual (°C) | 0.015935 | 0.988330 |
| 100-sample rolling maximum absolute thermal residual (°C) | 0.024980 | 1.985093 |

Before the fault, the two datasets have identical values in the compared signals and features. During the fault, the reported temperature and signed thermal residual separate as intended. After fault removal, the raw reported temperature and instantaneous residual return to nominal values. The rolling features remain elevated temporarily because their windows still contain samples from the fault interval.

## 6. Plot observations

1. **Reported temperature:** The faulted reported-temperature trace drops by approximately 2 °C during the shaded interval. The true simulated temperature remains unchanged.
2. **Signed thermal residual:** The faulted residual moves to approximately -2 °C and crosses the existing ±1 °C immediate supervisor reference thresholds.
3. **Absolute thermal residual:** The magnitude rises to approximately 2 °C during the fault. The absolute value indicates disagreement magnitude but not whether the sensor is under- or over-reporting.
4. **Rolling mean absolute thermal residual:** The feature rises gradually as faulted samples enter the 100-sample window and decays gradually after the fault is removed.

The thermal residual rate exhibits large changes at fault onset and recovery. This is expected from differentiating a step-like injected bias over a 0.01 s sample interval. The rate represents the change in the **residual**, not the physical battery temperature rate.

## 7. Interpretation

The experiment demonstrates, for this constructed scenario, that:
- the nominal and faulted datasets agree before fault injection;
- the configured -2.0 °C bias is applied to the intended reported-temperature signal for 100 records;
- the true simulated battery temperature is unchanged;
- the thermal residual is recomputed consistently with the reported temperature and observer estimate;
- the absolute thermal residual and rolling thermal features respond clearly to the injected condition; and
- the rolling features exhibit delayed recovery because their windows retain earlier faulted samples.

This is evidence that the Python data-level injection, feature processing and comparison workflow behaves as intended for this particular experiment.

## 8. Limitations and cautions

- This is one synthetic, data-level fault scenario based on one 3-second reference run.
- It does not prove detection performance across different driving conditions, battery states, temperatures, sensor noise levels or fault magnitudes.
- The true simulated temperature is evaluation-only and must not be used as a runtime inference input.
- The absolute residual removes the sign of the disagreement; retain signed residual evidence for fault-direction interpretation.
- The one-sample residual-rate feature is sensitive to abrupt steps and noise. Smoothing or a longer differentiation interval should be investigated before relying on it diagnostically.
- The 100-sample rolling features assume the reference's regular 100 Hz sampling. Timestamp gaps and irregular sampling require explicit handling before using these features on arbitrary logs or in a runtime interface.
- The plotted ±1 °C limits are existing C supervisor immediate thermal-residual reference thresholds. They are not approved JEV risk thresholds.
- Any flags or supervisor modes reconstructed by the Python scenario generator are Python-reproduced logic, not evidence from a new C/QNX execution.
- Host-side Python results do not establish QNX target behaviour, hard real-time performance, real-vehicle validity or functional safety.

## 9. Reproduction commands

Run from the repository root in PowerShell.

Generate the two scenarios:

```powershell
python scripts/generate_synthetic_scenarios.py
```

Generate features for the nominal scenario:

```powershell
python scripts/process_scenario_features.py --input results/synthetic_scenarios/nominal/v044_nominal.csv --output results/synthetic_scenarios/nominal/v044_nominal_features.json
```

Generate features for the faulted scenario:

```powershell
python scripts/process_scenario_features.py --input results/synthetic_scenarios/temperature_sensor_underreport/v044_temp_sensor_underreport.csv --output results/synthetic_scenarios/temperature_sensor_underreport/v044_temp_sensor_underreport_features.json
```

Compare before/during/after segments:

```powershell
python scripts/compare_scenario_segments.py
```

Generate comparison plots:

```powershell
python scripts/plot_scenario_comparison.py
```

Run the synthetic-scenario tests:

```powershell
python -m pytest -v scripts/test_synthetic_scenarios.py
```

Run the full script test suite:

```powershell
python -m pytest -v scripts
```

---

## 10. Outcome and next work

**EXP-001 outcome: successful controlled Python data-level experiment.**

Recommended follow-up:
1. Preserve this report and the scenario manifest as experiment evidence.
2. Keep generated CSV, JSON and PNG outputs out of Git unless the team explicitly decides to version selected artifacts and their provenance.
3. Review the thermal residual-rate definition and the rolling-window validity/timing behaviour.
4. Agree the runtime feature availability with Person A before treating any feature as deployable.
5. Proceed to the next controlled scenario, such as voltage sensor bias, only after the experiment report and current changes have been reviewed.

**Authority boundary:** JEV remains advisory. The deterministic QNX supervisor and independent powertrain protections retain control authority.
