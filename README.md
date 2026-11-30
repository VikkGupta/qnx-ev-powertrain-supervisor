# QNX Vehicle Motion & Powertrain Supervisor — v0.4.1 design baseline

A QNX 8.0 x86_64 multi-process EV powertrain simulation prototype. **v0.4 introduces a supervisor-owned independent battery thermal observer and a cross-domain residual bank** spanning thermal, electrical, power-conversion, and SOC/current relationships.


> **v0.4.1 status — documentation/design increment only:** the runnable C source, QNX applications, and current IPC protocol remain at the validated v0.4.0 implementation baseline (protocol v3). This package adds the approved-for-review 7-DOF / dual-motor vehicle-motion requirements and interface design. It does **not** implement the 7-DOF plant, TC, AYC, torque distribution, regenerative braking, or protocol v4. See `CHANGELOG.md` and `docs/vehicle_motion_srs_v0.1.docx`.

> **Scope and safety:** this is an educational simulation and engineering research prototype. It is not a production BMS, motor controller, vehicle ECU, safety-certified system, or validated physical battery protection function. v0.4 residuals are diagnostic-only and do not automatically modify the torque command.

## Project proposition

The project explores whether a QNX-native supervisor can evaluate the physical consistency of measurements from several EV powertrain domains, rather than relying only on individual sensor range checks. The supervisor maintains an independent approximate thermal state and calculates residuals between reported measurements and separate physical relationships.

The v0.4 increment establishes the deterministic integrity-monitoring foundation. Controlled fault injection, fault isolation, uncertainty-aware envelope synthesis, and AI-assisted classification are later increments; they are not claimed as implemented in v0.4.

## What changed in v0.4

- Added `src/evps_integrity.c` and `common/evps_integrity.h` for a supervisor-owned thermal observer and residual bank.
- Added residuals for reported-vs-estimated temperature, Thevenin voltage consistency, terminal power vs `V*I`, motor-vs-battery power conversion, and SOC change vs coulomb counting.
- Added per-residual threshold checks and a three-consecutive-sample persistence counter.
- Added residual fields to the supervisor reply and plant telemetry. The plant's true temperature remains evaluator-only and is never transmitted to the supervisor.
- Bumped `EVPS_PROTOCOL_VERSION` from 2 to 3 because the supervisor reply structure changed. Deploy all three v0.4 executables together; do not mix v0.2/v0.3/v0.4 processes.
- Added host-side integrity unit tests, including a 10,000-sample nominal trace and synthetic residual injections.

## Architecture

1. `vehicle_plant` — owns simulated physical state, creates sensor-visible measurements, requests decisions, applies only locally accepted torque, and emits evaluator telemetry.
2. `powertrain_limits` — calculates local battery and motor operating limits and independently revalidates the supervisor's torque proposal.
3. `vehicle_supervisor` — validates messages and basic operating envelopes; owns the independent thermal observer and cross-domain residual bank; reports immediate and persistent residual flags.

The QNX processes communicate through native synchronous message passing (`name_attach`, `name_open`, `MsgSend`, `MsgReceive`, `MsgReply`). No new QNX process was added in v0.4: integrity analysis runs inside the existing supervisor process. The host-side test and plotting tools do not participate in the QNX control path.

### v0.4 data path

```text
Vehicle Plant
  | sensor-visible measurements only
  +-----------------------> Powertrain Limits
  |                            | local operating envelope
  +--------------------------> Vehicle Supervisor
                               | independent observer + residual bank
                               | supervisor torque proposal
  Vehicle Plant <--------------+
       |
       +--> Powertrain Limits: independent local torque acceptance
       |
       +--> applies only locally accepted torque
```

The plant's true battery temperature and internal-loss bookkeeping remain evaluator-only. They can appear in the plant's local experiment log, but they are not part of the IPC measurement structure.

## Repository layout

```text
qnx-ev-powertrain-v0.4/
├── common/
│   ├── evps_messages.h
│   ├── evps_model.h
│   └── evps_integrity.h
├── src/
│   ├── evps_model.c
│   ├── evps_integrity.c
│   ├── vehicle_plant.c
│   ├── powertrain_limits.c
│   └── vehicle_supervisor.c
├── tests/
│   ├── test_evps_model.c
│   ├── test_evps_integrity.c
│   └── qnx_mock/sys/iofunc.h  # host-test shim only
├── tools/
│   └── analyze_v04.py
├── docs/
│   ├── vehicle_motion_srs_v0.1.docx
│   ├── vehicle_motion_design_baseline_v0.1.md
│   ├── architecture.md
│   ├── interface_contract.md
│   ├── model_assumptions.md
│   ├── integrity_engine.md
│   ├── v04_validation.md
│   └── next_steps.md
├── CHANGELOG.md
├── build.cmd
└── build_host_tests.cmd
```

## 1. Run host-side unit tests

These tests do not require QNX or VMware. Open a Visual Studio **Developer PowerShell** or **x64 Native Tools Command Prompt**, navigate to the project directory, and run:

```cmd
build_host_tests.cmd
```

The script builds and runs:

- `test_evps_model.exe` — physical-model functions.
- `test_evps_integrity.exe` — observer and residual-bank behaviour.

`tests/qnx_mock/sys/iofunc.h` supplies only the `_IO_MAX` message-ID constant needed to compile the shared message definitions on Windows. It is not used for QNX builds.

## 2. Build the QNX x86_64 applications

On Windows:

1. Open VS Code.
2. Select the installed QNX SDP in QNX Toolkit.
3. Select **QNX Commands → Open QNX Local Terminal**.
4. Change to the project directory.
5. Run:

```cmd
build.cmd
```

The script compiles the shared physical model and integrity module, then builds:

- `build\vehicle_plant`
- `build\powertrain_limits`
- `build\vehicle_supervisor`

These are QNX x86_64 executables, not Windows programs.

## 3. Deploy to a QNX target

Stop all running v0.2/v0.3 application processes before replacing their executable files. Set the target IP to the address reported by `ifconfig -a` inside QNX:

```powershell
$QNX_TARGET_IP = "YOUR_QNX_TARGET_IP"
```

From Windows PowerShell in the project directory:

```powershell
scp -o MACs=hmac-sha2-256 .\build\vehicle_plant .\build\powertrain_limits .\build\vehicle_supervisor "qnxuser@${QNX_TARGET_IP}:/data/home/qnxuser/"
```

If the OpenSSH client requires legacy SCP mode, retry with `-O`:

```powershell
scp -O -o MACs=hmac-sha2-256 .\build\vehicle_plant .\build\powertrain_limits .\build\vehicle_supervisor "qnxuser@${QNX_TARGET_IP}:/data/home/qnxuser/"
```

Open three SSH sessions:

```powershell
ssh -m hmac-sha2-256 "qnxuser@$QNX_TARGET_IP"
```

In each QNX session:

```sh
cd /data/home/qnxuser
chmod +x vehicle_plant powertrain_limits vehicle_supervisor
```

Start services in this order:

**Terminal 1 — powertrain limits:**

```sh
./powertrain_limits
```

**Terminal 2 — vehicle supervisor:**

```sh
./vehicle_supervisor
```

**Terminal 3 — vehicle plant:**

```sh
./vehicle_plant 100
./vehicle_plant 10000
```

The second command is a separate run; execute it after the first plant process exits. The simulation advances in 10 ms logical increments, but the current loop runs as fast as synchronous IPC allows. It is **not** a wall-clock 100 Hz real-time task.

## 4. Capture and analyse a run

From Windows PowerShell in the project directory:

```powershell
$QNX_TARGET_IP = "YOUR_QNX_TARGET_IP"
New-Item -ItemType Directory -Force results\raw | Out-Null
ssh -m hmac-sha2-256 "qnxuser@$QNX_TARGET_IP" "/data/home/qnxuser/vehicle_plant 10000" > results\raw\v04_10000_cycle_run.txt
```

The two server processes must already be running. Install the optional plotting dependency:

```powershell
py -m pip install -r requirements-analysis.txt
```

Then analyse and plot:

```powershell
py tools\analyze_v04.py results\raw\v04_10000_cycle_run.txt
```

The tool reports maximum absolute residuals, persistent-flag counts, final simulation state, and writes residual, temperature, power-flow, SOC and torque plots under `results/plots/`.

## v0.4.1 vehicle-motion design baseline (not yet implemented)

The new design baseline selects a 7-DOF planar vehicle model (longitudinal, lateral, yaw, and four wheel rotational states) and dual-motor front/rear AWD with an open differential on each axle. It specifies steering input, combined-slip tire forces, TC, brake-based AYC, front/rear axle torque distribution, regenerative braking, friction-brake blending, and a common actuator-allocation interface.

With one motor per axle and open differentials, the architecture does not provide independent left/right electric wheel torque. Initial yaw-moment control is therefore brake-based. See `docs/vehicle_motion_srs_v0.1.docx` for requirements and proposed protocol-v4 data structures.

The current C implementation remains the v0.4.0 longitudinal prototype and protocol v3. The new vehicle-motion functions are requirements only. Do not mix future protocol-v4 binaries with current protocol-v3 applications.

## Interpretation and limitations

- v0.4 residual thresholds are initial engineering thresholds, not statistically calibrated detection limits.
- The independent thermal observer uses a deliberately separate approximate parameter set and assumes the documented nominal initial pack temperature is 25°C. A different initial condition requires an explicit observer initialisation strategy.
- The terminal-power residual (`P_reported - V*I`) is an interface/channel consistency check. In the current plant, terminal power is calculated from `V*I`, so it is not an independent sensor redundancy claim.
- The motor/battery power-conversion residual checks the consistency of the configured efficiency relationship. In the current plant, the relationship is generated by the same model assumptions; it is not yet a validated independent motor/inverter measurement.
- The thermal and voltage residuals provide the primary independent-model comparisons in this increment. Their detection thresholds require nominal-noise calibration and controlled fault injection in v0.5/v0.7.
- The integrity monitor is **diagnostic-only in v0.4**. Its flags do not change operating mode or torque. Existing v0.3 supervisory range checks remain active.
- The pack and vehicle parameters are illustrative, not calibrated to a named production vehicle.
- VMware timing does not establish physical ECU hard-real-time performance.

## Development history

- **v0.1:** QNX cross-compilation, native execution, two-process IPC smoke test.
- **v0.2:** Three-process EV plant / powertrain-limits / supervisor vertical slice.
- **v0.3:** Shared power-flow model, Thevenin battery terminal-power solver, pack thermal model and portable physical-model tests.
- **v0.4:** Independent supervisor thermal observer, cross-domain residual bank, persistence flags and integrity unit tests.
- **Next:** controlled sensor-bias and cross-channel fault experiments; residual calibration; then deterministic fault isolation and uncertainty-aware envelope synthesis.
