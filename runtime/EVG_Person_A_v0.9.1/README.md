# EVG Person A v0.9.1 — deterministic torque allocation
Hackathon candidate. Host functional verification passes; QNX target verification, timing acceptance and actual JEV integration remain open. No source was pushed to GitHub by this package.

## What changed
- New pure deterministic allocator maximizes feasible signed aggregate wheel torque and selects the nearest feasible share to an internal simulated preference. Joint motor, tire, battery and reachable-slew constraints, explicit shortfall, zero-crossing and fixed-share fallback.
- Existing Guardian, dispatch and v0.9.0 physical equations retained; plant enum moved verbatim to shared parameter header. Runtime now uses allocator + Guardian + per-substep final physical check + existing time authorization + transactional energy step. Banner corrected to v0.9.1. Physical plant still identifies as v0.9.0/API v2. No live IPC or source-age checks.
- Offline matched-performance comparison and preference transition, actual CSV traces, independent Decimal oracle, mutation and trace checks.

Pinned v0.9.0 baseline commit 43e5d9f250dda2c644db0c315bdef5f82ccbcc1e; config SHA-256 df0c748355970f6d7e641e910b36e78e1ba2f126a9860e6e779020f216e74449 unchanged. Baseline Git package and old evidence retained. All motor parameters synthetic. Forward straight-line only.

## Reading order
1. docs/ALLOCATION_DESIGN.md
2. docs/VERIFICATION_REPORT.md and REQUIREMENTS_TRACE.csv
3. docs/QNX_RUNBOOK.md
4. docs/PERSON_B_INTERFACE.md
5. common/evg_allocation.h and src/evg_allocation.c

Verify before build: `python scripts/verify_package.py`. Build target via `scripts/build_qnx_runtime.cmd` after SDP environment; see runbook for copy/run/retrieve. On Linux, `python scripts/verify_host.py` rebuilds and runs functional suite and independent checks into `build/recheck/` without rewriting release evidence. No external Python dependencies for these verification scripts. Scheduled Linux tests use SCHED_OTHER by default and are not QNX timing evidence.

## Current evidence
363/363 native assertions; 1600/1600 independent allocation cases; 5005/5005 prior quadratic cases rerun; new mutation results 7/8 killed and one expected redundant-check mask; 5/5 prior physical mutations; 12000 offline steps independently reconstructed. Fixed 33.193615131 Wh vs simulated optimal 33.1238575532 Wh (0.2102% synthetic reduction), equal wheel work/speed, same shortfall steps. No live JEV result. Initial rounding defect found and fixed; evidence retained. Final Linux scheduled tests include two timing failures. QNX execution and joint acceptance pending. See report for details.
