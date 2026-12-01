# QNX Integrated Vehicle Dynamics & Motion Supervisor

**Release:** `0.4.3`
**Target:** QNX SDP 8.0, x86_64 VMware target; portable host regression with MSVC or GCC/Clang
**Telemetry:** CSV schema 1, 100 Hz supervisory/control records; 1 kHz vehicle integration

## What v0.4.3 adds

v0.4.3 integrates the 14-DOF vehicle model with a matching 800-V-class dual-motor AWD powertrain and a new supervisory integrity observer. The integrated path is a **single QNX executable** (`vehicle_motion_system`) suitable for the single-controller prototype architecture.

The integrated execution loop combines:

- 14-DOF vehicle dynamics: six sprung-body coordinates, four unsprung vertical coordinates and four wheel-spin coordinates.
- The nominal AWD EV register in `parameters/Nominal_AWD_EV_14DOF_Parameters_v0.1.json`.
- A 700 V nominal, 120 Ah battery model with registered OCV, resistance, current, power and thermal limits.
- Front/rear motor torque, speed and power envelopes; open differentials; motoring and regenerative efficiencies.
- Regenerative-to-friction brake blending, friction brake actuator lag and torque slew limits.
- Steering actuator lag and road-wheel rate limiting.
- Motion feasibility arbitration and an independent battery voltage/thermal/power/SOC observer.
- Versioned CSV output for offline review in the integrated dashboard.

The existing v0.4 powertrain and integrity processes remain in the release for backward comparison and regression. **They retain their original 330–380 V, 180 Ah, 65 kW illustrative battery model. They are not the powertrain used by the new EV14 integrated executable.** Do not combine their battery parameters with the EV14 700 V model.

## Architecture

```text
Scenario / driver request / road input
                 |
                 v
       Motion feasibility gate
                 |
                 v
    EV14 powertrain + battery limits
       | torque / regen / friction
       v
    Steering and brake actuator models
                 |
                 v
          14-DOF vehicle plant
                 |
          vehicle state feedback
                 v
    Independent battery integrity observer
                 |
                 v
       Supervisor mode + telemetry
                 |
          CSV schema 1, 100 Hz
                 |
          QNX file / SCP fetch
                 v
        Offline HTML dashboard
```

The EV14 plant, EV14 powertrain and EV14 supervisor are compiled into one application. The original three-process v0.4 architecture remains as a separate legacy test path. v0.4.3 does not claim that the legacy protocol-v3 services are IPC-connected to the new EV14 plant.

## Build and test on Windows

Open **Visual Studio 2026 Developer PowerShell** or an x64 Native Tools Command Prompt, then:

```powershell
cd C:\path\to\qnx-ev-powertrain-v0.4.3
.\build_host_tests.cmd
```

This compiles and runs six host regression suites, checks selected C defaults against the JSON parameter register, generates `results/raw/v043_host_reference.csv`, validates the CSV schema and rebuilds the offline dashboard.

Alternatively, with GCC or Clang and Python 3:

```bash
./build_host_tests.sh
```

The suite currently contains 141 assertions across the legacy model, legacy integrity, EV14 dynamics, EV14 powertrain, EV14 supervisor and integrated vehicle-motion system. It also runs four 5-second host manoeuvres and saves their CSVs under `results/scenarios/` plus a summary JSON under `results/reports/`.

## Build for QNX

Open **VS Code → QNX Commands → Open QNX Local Terminal**. Verify `QNX_HOST`, `QNX_TARGET` and `qcc` are available, then:

```cmd
cd C:\path\to\qnx-ev-powertrain-v0.4.3
build.cmd
```

The integrated target executable is:

```text
build\vehicle_motion_system
```

The build script also generates the legacy and standalone EV14 executables for regression and comparison.

## Run the integrated system on QNX

Copy the integrated executable from Windows PowerShell:

```powershell
scp -o MACs=hmac-sha2-256 .\build\vehicle_motion_system "qnxuser@192.168.12.128:/data/home/qnxuser/"
```

Connect to the QNX target:

```powershell
ssh -m hmac-sha2-256 qnxuser@192.168.12.128
```

Run from the QNX shell:

```sh
cd /data/home/qnxuser
chmod 755 vehicle_motion_system
./vehicle_motion_system 10 40 2 0.35 0 0.95 > vehicle_motion_v043.csv
wc -l vehicle_motion_v043.csv
tail -n 2 vehicle_motion_v043.csv
```

Arguments are:

```text
[duration_s<=120] [initial_speed_kph] [steering_deg]
[accelerator_0_1] [brake_0_1] [road_mu]
```

The executable runs a 100 Hz supervisory loop with ten 1 ms RK4 vehicle-plant steps per control record. CSV telemetry is written to standard output; the run summary is written to standard error. Redirecting standard output to a file keeps the CSV machine-readable.

## Fetch QNX telemetry and open the dashboard

From the extracted Windows project directory, run in PowerShell:

```powershell
.\tools\fetch_qnx_telemetry.ps1
```

By default, the script fetches `/data/home/qnxuser/vehicle_motion_v043.csv` from `qnxuser@192.168.12.128` to `results/raw/qnx_vehicle_motion_v043.csv` and runs the CSV validator when Python is available.

Open:

```text
dashboard\QNX_v0.4.3_Integrated_Dashboard.html
```

The dashboard opens with an embedded host reference run. Select **Load QNX CSV** to load the fetched target run. It is an offline, file-based handoff. There is no live TCP/HTTP telemetry stream in v0.4.3.

The dashboard has views for overview, body/wheel dynamics, powertrain torque and power, regen/friction blending, battery and integrity residuals, supervisor decisions, and raw data. Plotly is bundled locally under `dashboard/vendor/`; internet access is not required.

## Parameter integrity and model scope

The EV14 C defaults are checked against the JSON register by `tools/check_ev14_parameter_consistency.py`. The check covers 47 selected C defaults, including vehicle mass and wheelbase, battery voltage/energy-related values and limits, front/rear motors, gearing, efficiencies and brake limits.

The vehicle remains an **illustrative nominal passenger-EV model**, not an OEM-calibrated or measured vehicle. The linear combined-slip tire model and lumped suspension assumptions are prototype models. Continuous motor-power ratings and base-speed anchors are retained and parameter-checked, but a motor thermal/time-at-peak model is not implemented yet; runtime propulsion limiting currently uses peak torque, peak power, motor maximum speed and pack-level limits. Results must not be interpreted as physical-vehicle correlation or safety validation.

## v0.4.3 validation boundary

Host regression and reference telemetry generation are automated. QNX compilation, deployment and runtime of the new integrated executable must be completed on the user's QNX SDP 8.0 / VMware environment. Host–QNX numerical correlation, fault injection on target, performance/timing characterization and real-vehicle correlation remain outstanding. No ASIL or production-safety claim is made.

See:

- `docs/v043_integration_design.md`
- `docs/vehicle_motion_architecture_v0.3.md`
- `docs/v043_validation_plan.md`
- `docs/release_test_report_v0.4.3.md`
- `PERSON_A_HANDOFF.md`
