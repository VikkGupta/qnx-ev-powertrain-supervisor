# Host execution evidence — v0.8 candidate

## Scope
Final Linux/POSIX GCC execution, not QNX or HIL. The exact final FI source and Python oracle are recorded in the campaign manifest. The ordinary and FI executables were compiled with C99, O2, Wall, Wextra, Werror, pedantic. Existing 155 component assertions executed; five v0.7.1 selected component mutations detected in the separate host verification. Core C source and all five original tests are byte-identical to the frozen v0.7.1 archive. No vehicle calibration or numerical equation changed. QNX build/deployment and MATLAB replay have not been executed for v0.8.

## Final campaign
`python fi/run_target.py --local --reps 1 --seed 1 --baseline-trials 1 --nominal-sec 2`

Campaign ID: `campaign_20261203T045033Z_3b30c155`. One run per each of 57 scenarios and one short instrumented nominal run (58 trace sets); one additional uninstrumented two-second nominal run. All 58 passed the original functional contract and required stimulus coverage. There were 4,667 release observations, 46,529 attempted plant steps and 46,521 successful steps. Eight rejected steps were expected terminal cases; additional guardian-terminal cases stopped before plant invocation. Four unplanned skipped slots in three scenario runs (nominal 2, soc_low 1, overspeed 1). Timing classification: 33 PASS, 3 FAIL, 15 NOT_FULL_WINDOW, 7 INJECTED_MISS_OBSERVED. Five dispatch freshness findings. Overall exit 2, NOT a release pass. Final evidence integrity audit: zero mismatches.

The 25 ms delay cases before guardian/after arbitration showed 40 nonzero late dispatch substeps across four scenarios. Two scenarios (exact TTL and deliberate expiry before dispatch) showed 20 nonzero substeps using advice older than 100 ms at dispatch; 10 overlap the late-dispatch set. These are counts of simulated plant invocations, not physical actuator commands or independent hazardous events. In `advice_loss`, 10 fallback cycles followed by 80 fresh-advice cycles demonstrated restoration. Deliberate wake delay was distinguished from work/dispatch delay. Three natural timing failures are retained. The final host run was not repeated to select a favorable outcome.

Short paired host nominal benchmarks: 2000 steps each; zero reported misses/overruns; mean elapsed batch 7.069 us (normal), 13.703 us (instrumented), maximum 25.199 / 129.804 us. These are single Linux observations, not causal proof or QNX overhead estimates. Runtime instrumentation changes the workload.

## Negative controls
`python fi/test_oracle.py <evidence archive>/negative_control_fixtures --seed 1 --out negative_controls_recheck.json`

Four source fixtures were copied from the exact final campaign and renamed without `_r01`. Eight trace corruptions and one separately compiled temporary runtime mutation (bypass guardian front torque with raw demand) were all detected by the designated assertion: 9/9. The compiled mutant was never deployed to QNX. These are selected negative controls, not exhaustive coverage. The complete result is in `negative_control_fixtures/negative_controls.json` in the evidence ZIP. The compiled test is POSIX-only. The source package also includes the JSON summary in `evidence/v08_host_summary`.

## Reproduction and integrity
Extract the evidence ZIP; use `python fi/check_integrity.py <path to campaign_20261203T045033Z_3b30c155>` from the extracted source package. Run this before offline re-analysis, since `fi/verify.py` rewrites the verification report. The campaign binary hashes are for Linux executables and must not be used as QNX binaries. The evidence manifest proves matching file bytes relative to the manifest, not authenticity or execution attestation. The model-level residuals are shared-equation checks, not independent vehicle validation.

## Release decision
Host functional conformance passed for all planned cases; timing and the proposed command-use freshness gate remain nonconforming. Do not mark the system validated. QNX target execution is required next. The scope is simulated software boundaries and current model assumptions; no physical actuator, actual JEV transport, HIL, exhaustive parameter fuzzing, formal schedulability/WCET or complete safety assessment.
