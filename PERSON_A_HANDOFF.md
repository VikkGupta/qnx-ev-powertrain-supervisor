# Person A handoff — QNX/C engineering (v0.4.0)

## Ownership

This package is the Person A implementation baseline for `feature/qnx-integrity-c`.
It contains the complete QNX C application and its shared interfaces, physical-model
and integrity-engine modules, portable host tests, build scripts, and engineering
notes. It does not contain Person B's Python machine-learning pipeline or an AI model.

## Important version state

- The GitHub `main` branch remains at v0.2 as the known baseline.
- Apply this complete v0.4.0 project snapshot to the local checkout of
  `feature/qnx-integrity-c`, not to `main`.
- This snapshot includes the v0.3 physical-model work as well as the v0.4 integrity
  observer/residual-bank increment. It is intended to advance the Person A branch
  from v0.2 directly to the v0.4 development baseline.
- The QNX IPC protocol is version 3. Deploy all three v0.4 executables together;
  never mix v0.2/v0.3 and v0.4 processes.

## Apply it to the Git branch

1. In GitHub Desktop, open the repository and select `feature/qnx-integrity-c`.
2. Extract this ZIP. Open the extracted `qnx-ev-powertrain-v0.4` folder.
3. Copy the *contents* of that folder into the root of your local repository checkout.
   Do not copy the parent folder as a nested directory. Allow the existing project
   files to be replaced/updated when Windows asks.
4. Do not delete, move, or replace the repository's hidden `.git` directory.
5. Review the changed files in GitHub Desktop. Commit on
   `feature/qnx-integrity-c` with a message such as:
   `feat: add v0.4 cross-domain integrity engine`
6. Push/publish the branch. Confirm the branch selector still shows
   `feature/qnx-integrity-c` before committing.

## Person A build and test sequence

### 1. Portable host tests

Open **x64 Native Tools Command Prompt for VS 2026** (or a Visual Studio Developer
PowerShell), change directory to the project root, and run:

```cmd
build_host_tests.cmd
```

This runs the physical-model and integrity-engine unit tests. The package was also
checked in the preparation environment with GCC: 21 physical-model tests and 16
integrity tests passed. Re-run the supplied script on the Windows development
machine and record its actual output.

### 2. QNX build

Open **VS Code → QNX Commands → Open QNX Local Terminal**, select the QNX SDP 8.0
installation, change directory to the project root, and run:

```cmd
build.cmd
```

Expected outputs are `build\vehicle_plant`, `build\powertrain_limits`, and
`build\vehicle_supervisor`. Record the compiler output; do not describe the target
build as passed until it succeeds on the QNX toolchain.

### 3. Target execution

Deploy all three newly built executables to the QNX 8.0 x86_64 target. Stop any old
v0.2/v0.3 processes first. Start services in this order:

1. `powertrain_limits`
2. `vehicle_supervisor`
3. `vehicle_plant 100`, then a separate `vehicle_plant 10000` run

Save the complete terminal output under `results/raw/` and run
`tools/analyze_v04.py` against the captured log.

## What v0.4 does — and does not do

- Implements a supervisor-owned approximate thermal observer and cross-domain
  residual bank for temperature, voltage, terminal power, power conversion, and
  SOC/current consistency.
- Implements threshold checks and three-consecutive-sample persistence flags.
- Integrity flags are **diagnostic-only** in v0.4. They do not yet change the torque
  command or supervisory mode.
- Controlled fault injection, calibrated thresholds, fault isolation, uncertainty-
  aware torque-envelope synthesis, and AI-assisted classification are later work.
- This is a simulation/research prototype, not a production BMS/controller and not
  an ISO 26262 or ASIL-certified system.

## Acceptance gate for Person A

Do not call v0.4 integrated or target-validated until:

- the Windows host tests pass on the development machine;
- `build.cmd` succeeds with QNX SDP 8.0 for x86_64;
- all three v0.4 processes run together on the QNX VMware target;
- a 10,000-cycle trace is captured and analysed;
- residual flags and protocol version are checked in the captured output.
