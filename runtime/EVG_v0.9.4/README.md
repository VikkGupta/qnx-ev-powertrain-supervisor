# EVG–JEV v0.9.4 — Centralized Adaptive Energy Intelligence

**Development candidate / Linux host verified. QNX and long-journey performance acceptance remain open.**

A distributed EV supervisory demonstrator: 1 ms model integration, 100 Hz independent C EVG control, 20 Hz Python JEV advisory. Online motor-loss estimation, confidence-weighted battery-chemical-power optimization, causal demand forecasts, measurement fault injection, UDP v2 dynamic driving and restart-safe advisory sequencing. The original C plant, Guardian, allocator, dispatch and Person B optimizer sources are retained unchanged. Version 1 wire protocol and original offline runners remain compatible.

## Quick start

From the extracted release directory (Python 3.10+ and GCC on Linux/WSL; QNX build separately):

```sh
python scripts/verify_package.py
python scripts/verify_v094.py
python scripts/run_v094.py 1 3 adaptive build/s01_adaptive
python scripts/run_v094.py 1 3 nominal build/s01_nominal
python scripts/run_v094.py 1 3 oracle20 build/s01_oracle
python scripts/run_campaign_v094.py build/campaign094
python scripts/check_v094.py build/campaign094 --report build/campaign094/audit.json
python scripts/run_live_v094.py build/live094
python scripts/run_restart_v094.py build/restart094
```

All output paths must be fresh. For noise use `--fault M2 --seed 731`. `scripts/plot_adaptive_results.py` is optional and requires matplotlib. Offline operation does not require MATLAB or QNX. Windows QNX SDK deployment: `docs/QNX_RUNBOOK_v094.md`.

## Read first

- `docs/ARCHITECTURE_v094.md`: data/authority boundaries.
- `docs/JEV_ALGORITHM_SPEC.md`: estimation, confidence, prediction and optimization.
- `docs/INTERFACE_v2.md`: wire layout and lease policy.
- `docs/VERIFICATION_v094.md`: requirements, acceptance status, failures and limitations.
- `evidence/v094/audit.json`: full evaluated metrics. The separate evidence ZIP contains all raw traces, full host logs and pre-restart development evidence.
- `docs/REQUESTED_SCOPE_v094.md`: original requested design and acceptance targets.

## Headline evidence

S01-U3 noise-free recovery 88.68%, 100 W noise 89.54% (one seed), S12-U3 15.92%, S13-U5 51.16%; the latter two fail 80% recovery target. All primary cases matched mechanical performance. 14/14 original nominal CSVs exactly reproduced; 25 offline runs audited. Final host live dynamic coverage 99.57%, drop and real HPC restart recovery demonstrated; QNX target is NOT verified. No predictive MPC or joint bias estimation. No production safety or physical vehicle claims.

Historical v0.9.3.1 files and evidence retained under their original names for traceability. The new package SHA manifest is independent of historical manifests.
