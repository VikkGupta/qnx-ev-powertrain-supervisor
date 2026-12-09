# EVG Person A v0.9.0 — hackathon energy-model candidate

Release label: **v0.9.0 (Person A; user also refers to v0.0.9)**. Status: host component-verified development candidate; QNX target build/execution, joint model approval and integration are OPEN. This is the next increment toward the December 15 submission, not the final submission.

## What is delivered
- Separate C99 motor/inverter loss, battery envelope/point, bounded quadratic limiter and transactional energy modules, integrated into the inherited vehicle plant.
- New energy model API v2, still 56 baseline parameter slots, 8 states, 5 inputs and 32 diagnostics. New status 8 for energy infeasibility. Original Guardian and dispatch source/header unchanged.
- Versioned synthetic configuration in `config/model.json` with generated C defaults. SHA-256 printed on runtime start. Both motors remain energized at zero torque. Signed R coefficient -0.006/K matches Person B's analytical cases; legacy source remains unchanged.
- Exact original v0.8.3 archive under `baseline/`. Legacy constant efficiency is retained as a separate build, not a selectable mode in the new executable. Old MATLAB/trace oracles are not valid for the new electrical model.
- Original Person B reference files under `reference/`; native C adapter generated from the exact JSON expected values. 10 actual C-generated model comparison cases and a paired offline plant experiment included in `evidence/`.

## Read first
`docs/MODEL_AND_INTERFACE.md`, `docs/VERIFICATION_REPORT.md`, `docs/QNX_RUNBOOK.md`, `docs/REQUIREMENTS_TRACE.csv`.

## Linux host verification
Requires Python 3 and GCC (or compatible compiler via CC). From the root:

```
python3 scripts/verify_package.py
python3 scripts/verify_host.py
```

This rebuilds and runs the component suites, independent numerical oracle, mutants, shared output export and paired offline comparison. It regenerates evidence files; check original archive integrity before running. The real-time scheduler test is separate: on this Linux host the inherited scheduler setup rejected RR (EINVAL); this is not a QNX target result. No build binaries are distributed.

## QNX target verification
Windows CMD with QNX SDP 8.0 and Python 3: see `docs/QNX_RUNBOOK.md`. Build all C tests and target apps with `scripts\build_qnx_runtime.cmd`. Transfer and run them on the x86_64 QNX VM. The offline comparison is not the scheduled runtime. The scheduled runtime uses the existing Guardian and gate, fixed 50/75 Nm shaft requests and no JEV input.

## Person B handover
Send `config/model.json`, `docs/MODEL_AND_INTERFACE.md`, `evidence/c_shared_model_points.csv`, and the four module headers in `common/` (or this full package). Compare B1.5 against both unchanged independent reference vectors and C model outputs. New model uses state-dependent SOC/thermal power envelopes; do not compare a raw battery-point call without derating to a derated plant call. No live DTO or serialization frozen. No changes to Person B's branch.

## Release blockers
G1 joint model sign-off, QNX cross-build and run, target timing and fault acceptance, total-wheel-demand allocator v0.9.1, live source-fresh advisory adapter, integrated matched-performance comparison, submission licensing and release/tag. No AI, real motor calibration, or real-vehicle safety/efficiency claim. Straight-line forward motoring/regen only; standstill, reverse, mixed signs and cornering rejected. At a state with unavailable power and unserved fixed losses the energy plant rejects rather than invents energy; the runtime terminates. Not a validated degraded-operation policy for a physical car.
