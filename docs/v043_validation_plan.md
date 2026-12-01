# v0.4.3 Validation Plan and Status

## Completed on the development host

| Check | Evidence | Status |
|---|---|---|
| Legacy physical model | 21 assertions | Passed |
| Legacy integrity engine | 16 assertions | Passed |
| EV14 14-DOF plant | 39 assertions | Passed |
| EV14 700 V powertrain | 35 assertions | Passed |
| EV14 battery observer | 11 assertions | Passed |
| Integrated vehicle-motion system | 19 assertions | Passed |
| Selected parameter consistency | 47 checked C defaults vs JSON register | Passed |
| Host telemetry generation | 3 s, 300 supervisory rows, 3,000 1 ms plant steps | Passed |
| Telemetry validation | 66 columns, finite values, increasing sequence/time, SOC and voltage envelopes | Passed |
| Dashboard generation and browser smoke test | Embedded host reference, Plotly render, navigation, QNX CSV import and CSV download | Passed |
| GCC host build/regression | `./build_host_tests.sh` | Passed |
| Clang host build/regression | `CC=clang ./build_host_tests.sh` | Passed |
| Clang static analysis | Five integrated C source files | No diagnostics |
| MSVC batch regression | `build_host_tests.cmd` | Pending user-side run |
| QNX qcc build and target runtime | `build.cmd` and integrated QNX run | Pending user-side run |

Total host assertions: **141 passed, 0 failed**. Four additional 5 s scenario runs passed telemetry validation: nominal turn/acceleration, straight acceleration, regenerative braking and low-friction turn; low-μ correctly returned `DEGRADED` with `LIMIT` verdicts and no integrity flags.

## Required on the QNX 8.0 target

1. Open QNX Local Terminal and run `build.cmd`.
2. Confirm `build\vehicle_motion_system` is produced by qcc.
3. SCP the executable to `/data/home/qnxuser`.
4. Run a 10 s nominal scenario and capture its stderr summary.
5. Run a straight-line propulsion case, steering case, braking/regen case and low-friction case.
6. Fetch each CSV with `tools/fetch_qnx_telemetry.ps1` and validate it.
7. Compare QNX and host output at identical input settings. Report maximum absolute and RMS error per key state.
8. Record runtime execution duration, CPU load if available, memory usage and output file integrity.

## Fault and boundary tests

- Low/high SOC and pack current/terminal power saturation.
- Battery temperature derating between 50 and 60 °C.
- Charge acceptance reduction at high SOC.
- Motor speed and peak power envelopes; add a continuous-power/thermal-duration model before treating continuous ratings as enforced constraints.
- Braking with high SOC and reduced regenerative acceptance; confirm friction brake fills the shortfall.
- Steering rate and brake torque slew limits.
- Low-friction high-curvature path and motion `LIMIT`/`REJECT` outcomes.
- Synthetic thermal, voltage, terminal-power, conversion and SOC/current inconsistency with observer persistence.
- Invalid/non-finite scenario inputs and oversized time steps.

## Acceptance gates before v0.5

- All host regression tests pass on MSVC and GCC/Clang.
- QNX qcc build and target smoke tests pass.
- Host and QNX runs agree within documented numeric tolerances for the same deterministic input.
- Telemetry from QNX loads in the dashboard and metadata/schema checks pass.
- No unexplained supervisor flags or non-finite states in the nominal test matrix.
- All known model assumptions, limitations and test evidence reviewed and accepted.

## Not claimed by v0.4.3

No hard real-time benchmark, automotive hardware integration, physical vehicle correlation, ASIL argument, ISO 26262 work product or production safety certification is implied by host or VMware success.
