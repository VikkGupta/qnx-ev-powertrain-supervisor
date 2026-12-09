# v0.9.0 target verification addendum — 2026-12-09

Status: nominal QNX target verification passed, based on the user-supplied console output. This addendum supersedes only the historical "QNX not executed" status in the original host candidate documentation; original files and manifest are intentionally unchanged.

Model: `0.9.0-energy-synthetic`, API v2. Configuration SHA-256: `df0c748355970f6d7e641e910b36e78e1ba2f126a9860e6e779020f216e74449`. This matches the exact distributed `config/model.json` bytes. No calibrated vehicle or motor claims. No independently captured target executable hashes.

## QNX evidence

| Test | Result | Evidence |
|---|---|---|
| Energy/plant | 35/35 | Earlier user-pasted console output |
| Analytical reference assertions | 145/145 | Earlier user-pasted console output |
| Guardian/time/dispatch/schedule | 39+18+23+62 = 142/142 | Earlier user-pasted console output |
| 2 s diagnostic | 200 batches, 2000 steps, exit 0 | Earlier user-pasted console output |
| 5 s strict | 500 batches, 5000 steps, exit 0 | nominal_campaign_20261209.txt |
| 30 s diagnostic | 3000 batches, 30000 steps, exit 0 | same |
| Three 10 s strict runs | 1000 batches, 10000 steps each, all exit 0 | same |

Aggregate six separate nominal windows: 67 s simulated, 6700 batches, 67000 committed steps, zero reported skips, deadline misses or overruns. All scheduled runtime decisions used no-advice fallback; no external receiver. Worst reported wake lateness 8185.094 us, worst batch 1577.478 us (different windows). These do not establish WCET or hard-real-time acceptance. Old runtime report banner v0.7.1 is stale; model and configuration identity reported correctly. No new fault or load campaign.

QNX offline analytical comparison (earlier pasted output): 4000 steps each; fixed 30.1896326873 Wh, analytical 30.1209808049 Wh; 0.2274% reduction under synthetic parameters, zero reported speed difference, maximum wheel torque error 2.27373675443e-13 Nm. Not a scheduled runtime or JEV/AI optimization result. Actual target paired CSV should be retrieved by Person A and archived separately; the original host CSV is already in the package.

## Person B immediate tasks

1. Pin the exact config artifact/hash and preserve existing analytical vectors. See `../../config/model.json`, `../../docs/MODEL_AND_INTERFACE.md`, `../../reference/verification/jev_v09/analytical_reference_vectors_v1.json`.
2. Compare Python independently against original analytical cases (derating disabled for fixture semantics), then against all 10 actual C operating points in `../c_shared_model_points.csv`. Check signs, loss coefficients, SOC/thermal terminal power derating, and 0/1/2 battery statuses (OK/invalid/infeasible); map status semantics, not unsupported detailed reason codes. Preserve infeasible points, do not treat them as accepted plant outputs. C CSV is not independent oracle.
3. For each valid scalar, proposed tolerance abs(C-Python) <= 1e-8 + 1e-9*abs(reference); agree exact status semantics and report all mismatches with inputs and both outputs. Record Python commit, parameter hash, tests and results. Do not tune expected values. Blank outputs on infeasible points are not numbers to compare.
4. Return a deterministic instantaneous beta preference in [0,1] with explicit valid/infeasible/unavailable status, signed aggregate wheel torque input, adapter-independent DTO. No direct torque authority. Keep full transport and allocator work deferred until shared interface approval.
5. Review the synthetic parameters and derating policy together before G1 sign-off. Predictive/AI expansion is not required for the immediate model alignment task.

Person A proceeds with v0.9.1 deterministic allocation and coordinated slew, final joint feasibility and authority checks. Existing 0.9.0 plant limiter only scales a fixed candidate split, not joint optimal allocation. C/Python parity, source-age checks, integrated FI, loaded timing, calibration and live IPC remain open. No repository publication performed by this addendum.
