# Person A Handoff — v0.4.3 Integrated Vehicle Motion

## Release position

v0.4.3 combines the 14-DOF vehicle plant, EV14-matched 700 V battery and dual-motor AWD powertrain, actuator shaping, motion feasibility and an independent EV14 battery integrity observer into one integrated executable: `vehicle_motion_system`.

The host regression contains 141 assertions across six test suites and currently passes. A four-case host manoeuvre matrix (nominal steering/acceleration, straight acceleration, regenerative braking and low-friction turning) is also generated and validated. The brake case slows from 80 to 12.04 km/h with SOC rising to 80.033%; the low-μ turn correctly produces `DEGRADED`/`LIMIT` without battery-integrity flags. The host reference simulation produces 300 rows over 3 s at 100 Hz while integrating the vehicle model at 1 kHz. A parameter consistency check confirms 47 selected C defaults against the EV14 JSON register. The integrated QNX build/runtime still needs to be performed on the user's QNX SDP 8.0 target.

## Important parameter separation

- New integrated EV14 path: 700 V nominal, 120 Ah, 84 kWh-class, 250 kW discharge / 140 kW charge, front/rear motors 90/135 kW and 200/280 Nm.
- Legacy v0.4 EVPS path: original 330–380 V, 180 Ah, 65 kW illustrative battery. Left unchanged for regression continuity.
- Do not use the legacy EVPS powertrain process as the battery controller for the EV14 plant.

## Build/test

Windows host regression in VS 2026 Developer Command Prompt:

```powershell
.\build_host_tests.cmd
```

GCC/Clang host route:

```bash
./build_host_tests.sh
```

QNX build in QNX Local Terminal:

```cmd
build.cmd
```

Integrated target executable: `build\vehicle_motion_system`.

## QNX target run

```powershell
scp -o MACs=hmac-sha2-256 .\build\vehicle_motion_system "qnxuser@192.168.12.128:/data/home/qnxuser/"
ssh -m hmac-sha2-256 qnxuser@192.168.12.128
```

On QNX:

```sh
cd /data/home/qnxuser
chmod 755 vehicle_motion_system
./vehicle_motion_system 10 40 2 0.35 0 0.95 > vehicle_motion_v043.csv
wc -l vehicle_motion_v043.csv
tail -n 2 vehicle_motion_v043.csv
```

The program writes telemetry to stdout and a concise run summary to stderr. The 10 s run should produce 1 header plus 1,000 data records.

## Dashboard telemetry workflow

1. Run the integrated executable on QNX and create `vehicle_motion_v043.csv`.
2. From the extracted Windows project folder, run `tools\fetch_qnx_telemetry.ps1` in PowerShell.
3. Open `dashboard\QNX_v0.4.3_Integrated_Dashboard.html` in Edge/Chrome.
4. Click **Load QNX CSV** and select `results\raw\qnx_vehicle_motion_v043.csv`.

Dashboard is offline and file-based; it is not a live socket connection.

## Before v0.5

- Confirm v0.4.3 QNX build and target execution.
- Run nominal, acceleration, braking/regen, steering and low-μ cases.
- Validate schema on QNX CSV and compare host/QNX output.
- Review supervisor modes, limits and integrity residuals.
- Resolve any numerical or physical-model issues and update the test report.

No QNX v0.4.3 test, host/QNX equivalence, hard real-time performance or vehicle validation should be claimed until those checks have actually passed.
