# v0.4.3 Integration Design

**Release:** 0.4.3
**Status:** Host-implemented; QNX target verification pending
**System:** QNX Integrated Vehicle Dynamics & Motion Supervisor

## 1. Design intent

v0.4.3 brings the 14-DOF full-car model and an EV14-matched battery/powertrain model into one coordinated executable. It preserves the v0.4 legacy low-voltage plant, powertrain-limit service and integrity supervisor for comparison, but does not route the new 700 V EV14 model through those old services.

This separation is intentional. The old EVPS model and its integrity observer use a 330–380 V, 180 Ah illustrative pack. The EV14 nominal register defines a 700 V nominal, 120 Ah, 84 kWh class pack. Reusing the old powertrain service unchanged would apply incompatible voltage/current/power assumptions.

## 2. Integrated execution architecture

```text
Command / scenario inputs
  steering target, accelerator, brake, road μ, grade, bank, wheel road heights
                 |
                 v
  EV14 trajectory feasibility assessment (100 Hz)
                 |
                 v
  EV14 700 V battery + dual-motor powertrain (100 Hz)
      | front/rear torque requests and applied shaft torques
      | signed pack power/current, regen and friction brake blend
                 |
                 v
  Steering actuator model + four friction-brake actuator outputs
                 |
                 v
  EV14 full-car plant (10 × 1 ms RK4 steps per 10 ms control step)
                 |
                 v
  Vehicle state / tire loads / friction utilisation
                 |
                 +----> independent EV14 battery integrity observer
                 |
                 v
  Mode arbitration + CSV schema 1 telemetry (100 Hz)
                 |
                 v
  QNX file -> SCP -> offline HTML dashboard
```

The modules are linked into `vehicle_motion_system`:

- `ev14_model.c`: vehicle dynamics and RK4 plant.
- `ev14_powertrain.c`: 700 V battery, front/rear motors, axle torque constraints, regen and friction-brake blending.
- `ev14_supervisor.c`: battery observer, residual evaluation, persistence flags and operating-mode arbitration.
- `vehicle_motion_system.c`: 100 Hz orchestration, actuator shaping, 1 kHz physics substeps and telemetry serialization.
- `vehicle_motion_supervisor.c`: scenario CLI and CSV runner.

## 3. Parameter ownership

The authoritative EV14 nominal register is:

- `parameters/Nominal_AWD_EV_14DOF_Parameters_v0.1.json`
- `parameters/Nominal_AWD_EV_14DOF_Parameter_Register_v0.1.csv`

The integrated EV14 powertrain defaults use the register's:

| Parameter | Value |
|---|---:|
| Nominal pack voltage | 700 V |
| Pack capacity | 120 Ah |
| Pack energy class | 84 kWh |
| OCV at 0 / 50 / 100% SOC | 620 / 713 / 806 V |
| Pack resistance at 25 °C | 35 mΩ |
| Maximum discharge current | 360 A |
| Maximum charge current | 200 A |
| Maximum discharge / charge power | 250 / 140 kW |
| Pack thermal capacity | 450 kJ/K |
| Pack cooling UA | 100 W/K |
| Front motor peak power / torque | 90 kW / 200 Nm |
| Rear motor peak power / torque | 135 kW / 280 Nm |
| Front / rear gear ratio | 9:1 / 9:1 |
| Gear efficiency | 0.97 |
| Motoring efficiency | 0.94 |
| Regeneration efficiency | 0.90 |
| Front / rear friction-brake maximum | 3,000 / 2,400 Nm per wheel |
| Nominal brake bias | 62% front / 38% rear |
| Brake actuator time constant | 30 ms |
| Brake torque slew limit | 20,000 Nm/s |
| Steering actuator time constant | 80 ms |
| Road-wheel steering rate limit | 0.60 rad/s |

`tools/check_ev14_parameter_consistency.py` compares 47 selected source defaults with the JSON parameter register. A passing result means the checked defaults agree with the selected register fields; it is not an exhaustive generated-configuration mechanism.

## 4. Control and power flow

At each 10 ms control step:

1. Validate finite/range-bounded driver and road inputs.
2. Construct a trajectory-demand point and evaluate kinematic/dynamic feasibility.
3. Reduce propulsion when the motion verdict is `LIMIT`; inhibit propulsion for `REJECT`.
4. Calculate front/rear axle motor requests from accelerator demand and apply each motor's torque, speed and power envelopes.
5. Calculate pack current and terminal voltage using the signed Thevenin relation. Enforce pack current, discharge/charge power, SOC and temperature envelopes.
6. Bound regenerative wheel torque by motor and pack charge acceptance; supply the remaining requested braking with friction brakes.
7. Apply steering first-order lag and road-wheel rate limiting, and brake actuator lag/slew limiting.
8. Integrate the 14-DOF plant in ten 1 ms RK4 substeps.
9. Update the independent battery observer and residual persistence logic.
10. Arbitrate `NORMAL`, `DEGRADED` or `SAFE` and emit one telemetry record.

The integrated model uses front and rear motors with an open differential on each axle. It supports front/rear torque distribution, but it does not command left/right independent electric wheel torque. Peak torque, peak power and maximum motor speed are applied in the runtime limit function. Continuous motor-power ratings and base-speed anchors are stored and checked against the parameter register, but a motor thermal/time-at-peak model is not implemented in v0.4.3; continuous-power derating remains an explicit follow-up item.

## 5. Integrity observer

The EV14 observer is intentionally separate from the legacy EVPS observer because the battery voltage and capacity assumptions differ. It estimates battery temperature and evaluates:

- thermal residual;
- voltage model residual;
- terminal power versus voltage-current consistency;
- power-conversion consistency;
- SOC/current coulomb-count consistency;
- sample sequence and input validity.

The observer uses a deliberately offset parameter set for the thermal estimate. It is not fed the plant's true battery temperature. Residual thresholds and three-sample persistence are engineering prototype settings, not safety-calibrated limits.

## 6. Telemetry interface

CSV schema version 1 has 66 columns. It records:

- time and sequence;
- body position, velocity, acceleration, Euler angles and angular rates;
- four wheel normal loads and tire friction utilisation;
- steering target/actual and driver inputs;
- requested/applied front/rear motor torque, motor speeds and mechanical powers;
- battery SOC, OCV, terminal voltage/current/power, I²R loss and temperature channels;
- observer estimate and five residuals;
- charge/discharge envelopes and regen/friction brake torque;
- powertrain, motion and integrity flags, motion verdict and supervisor mode.

The executable writes the CSV header and rows to stdout. Run it with stdout redirected to a file on QNX. The summary is written to stderr. The Windows fetch helper uses SCP to copy the file and invokes the schema validator.

## 7. Dashboard connection

The HTML dashboard is file-driven:

1. Generate `vehicle_motion_v043.csv` on QNX.
2. Fetch it with `tools/fetch_qnx_telemetry.ps1`.
3. Open `dashboard/QNX_v0.4.3_Integrated_Dashboard.html` in a browser.
4. Select **Load QNX CSV**.

The page includes an embedded host reference run and allows CSV import, raw-row inspection and CSV download. Plotly is bundled locally. No socket service, HTTP server or QNX-side web server is required. Live streaming is explicitly outside v0.4.3 scope.

## 8. Limitations

- Nominal parameters are engineering assumptions for a generic passenger EV, not measured OEM data.
- The tire model is a simplified linear/combined-slip model; it is not Magic Formula calibrated.
- Suspension kinematics and compliance are lumped; this is not a full multibody model.
- The motion supervisor is prototype feasibility arbitration, not a production safety monitor.
- One integrated process does not by itself establish hard real-time behaviour or functional-safety compliance.
- The target QNX build, QNX runtime, host–target correlation and target fault injection must still be completed for v0.4.3.
