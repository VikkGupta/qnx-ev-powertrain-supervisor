# Release Test Report — v0.4.3

**Test date:** 1 December 2026
**Build under report:** GCC 13-style host toolchain and Clang 17 host toolchain; QNX target build not yet executed for v0.4.3
**Telemetry contract:** Schema 1, 66 columns

## Regression results

| Suite | Assertions | Result |
|---|---:|---|
| Legacy EVPS physical model | 21 | Passed |
| Legacy EVPS integrity | 16 | Passed |
| EV14 14-DOF vehicle model | 39 | Passed |
| EV14 integrated powertrain | 35 | Passed |
| EV14 supervisor integrity | 11 | Passed |
| Integrated vehicle-motion system | 19 | Passed |
| **Total** | **141** | **141 passed / 0 failed** |

## Parameter consistency

`tools/check_ev14_parameter_consistency.py` passed. It checks 47 selected C defaults against the v0.1 JSON parameter register, including selected battery, front/rear motor, gearing, efficiency, braking, vehicle mass and wheelbase fields. The original EVPS low-voltage model is kept separate.

## Host reference run

Command:

```sh
./build/vehicle_motion_system_host 3 40 2 0.35 0 0.95 > results/raw/v043_host_reference.csv
```

Observed result:

- 3.000 s simulation.
- 300 control/telemetry records at 100 Hz.
- 3,000 vehicle integration steps at 1 kHz.
- Final speed approximately 60.785 km/h.
- Final SOC approximately 79.938%.
- Battery temperature approximately 25.002 °C.
- Final mode NORMAL; integrity flags zero.

The generated CSV passed `tools/validate_motion_telemetry.py`: 300 records and 66 columns, strictly increasing time/sequence, finite numeric fields, SOC within 5–95% and voltage within the configured 800-V-class plausibility band.

## Host manoeuvre matrix

A four-case host matrix also passed. Each CSV was schema-validated and contained no battery-integrity flags:

| Scenario | Inputs (initial speed, steer, accel, brake, μ) | Final speed | Final SOC | Final mode |
|---|---|---:|---:|---|
| Nominal steering + acceleration | 40 km/h, 2°, 0.35, 0, 0.95 | 73.96 km/h | 79.882% | NORMAL |
| Straight acceleration | 40 km/h, 0°, 0.40, 0, 0.95 | 80.48 km/h | 79.858% | NORMAL |
| Straight braking / regeneration | 80 km/h, 0°, 0, 0.50, 0.95 | 12.04 km/h | 80.033% | NORMAL |
| Low-friction turn | 30 km/h, 8°, 0.20, 0, 0.30 | 40.58 km/h | 79.967% | DEGRADED |

The low-friction case produced 500 `LIMIT` verdicts and a `DEGRADED` mode without integrity faults. The braking case reduced speed and increased SOC, consistent with the prototype regenerative-braking calculation. Exact CSVs are in `results/scenarios/`; the aggregate report is `results/reports/v043_host_scenario_matrix.json`.

## Dashboard

The release includes `dashboard/QNX_v0.4.3_Integrated_Dashboard.html`, its local Plotly dependency and a repeatable generator. The HTML embeds the reference host run; it also imports an external QNX CSV file and provides charting, metadata and raw-row inspection. Browser-level checks verified the embedded plots, navigation, QNX-named CSV import and CSV download with no JavaScript page errors. The PowerShell fetch helper automates SCP retrieval and invokes telemetry validation if Python is available.

## Target verification still required

The Windows MSVC batch pipeline is included but has not been executed in this release session. The v0.4.3 integrated executable has not yet been compiled using the user's QNX `qcc` toolchain or run on the VMware QNX guest in this release session. The successful v0.4.2 QNX build/runtime evidence does not substitute for testing the newly integrated v0.4.3 executable. Host-to-QNX numerical correlation remains a release gate before v0.5.

## Limitations

- Motor continuous-power ratings and base-speed anchors are present in the shared parameter register and consistency check, but continuous-power/peak-duration derating is not yet a runtime motor thermal model. Runtime motor limits use peak torque, peak power, max speed and pack limits.

- Generic nominal EV parameterisation; no OEM calibration.
- Tire and suspension models are prototype approximations.
- No live TCP/HTTP telemetry; QNX-to-dashboard handoff is CSV/SCP.
- No proof of hard real-time behaviour or functional safety.
