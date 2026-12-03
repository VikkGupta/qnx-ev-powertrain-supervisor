# EVG v0.8 — QNX integration fault-injection candidate

**Status: host-executed candidate; QNX 8 target execution pending. Not a production controller.**

The original v0.7.1 C guardian, plant, calibration, API and component tests are unchanged. The non-FI runtime is still v0.7.1 behaviour. The separate `evg_qnx_rt_fi` executable is built from the same application with `EVG_FI` enabled. Never use the FI binary to drive physical hardware. See `docs/V08_REQUIREMENTS.md`, `docs/scenario_matrix.csv`, `docs/TRACE_CONTRACT.md`, and `docs/HOST_EVIDENCE.md`.

## Windows CMD / QNX 8 VM

Extract the top-level folder into `C:\QNX\EVG_QNX_RT_Application_v0.8`. Use Windows Command Prompt (not a QNX SSH shell or PowerShell). Start your existing VM; defaults are `qnxuser@192.168.12.128` and `/data/home/qnxuser/EVG_QNX_RT_Application_v0.8`.

```bat
cd /d C:\QNX\EVG_QNX_RT_Application_v0.8
call "%USERPROFILE%\qnx800\qnxsdp-env.bat"
where qcc
scripts\v08_qnx.cmd --reps 1 --baseline-trials 1
echo V08_EXIT=%ERRORLEVEL%
```

This cross-compiles seven executables, creates a new unique remote directory, transfers the binaries and script, executes five existing C test suites, runs one normal-vs-traced 30 s nominal pair and all 57 fault-injection scenarios, retrieves the full evidence and executes the offline verifier. OpenSSH can ask for the VM password at the four transfer/execution stages. QNX does not need Python or MATLAB; Python 3 is used on Windows. The default SSH MAC is the one used by the prior versions. Use `--remote USER@HOST` if changed. No need to manually SSH or pre-create the directory.

Default: 57 scenario runs plus two 30 s benchmarks, each scenario generally 1 s (regen 4 s; early terminal cases shorter). Target storage grows with repetitions because every 1 ms attempted step is logged. Ensure adequate VM disk space and keep prior evidence. No automatic cleanup or overwriting of previous campaigns. A single campaign may produce tens of MB to over 100 MB uncompressed; monitor disk if increasing reps. If only running the scenario matrix, omit the nominal pair with `--baseline-trials 0`.

### Repeat or isolate findings

```bat
scripts\v08_qnx.cmd --reps 5 --seed 9200 --baseline-trials 3
echo V08_EXIT=%ERRORLEVEL%
```

285 scenario runs plus six nominal benchmark processes. Repetition rotates order and changes the deterministic input sweep's seed; fixed cases still repeat the same planned faults. These are not statistically independent vehicle trials. Start with one repetition first.

```bat
scripts\v08_qnx.cmd --scenario late_diag --scenario late_strict --scenario overrun_diag --scenario overrun_strict --scenario dispatch_delay --scenario advice_expire_dispatch --scenario advice_ttl_exact --scenario partial_fault --baseline-trials 0
echo V08_EXIT=%ERRORLEVEL%
```

The runner can choose `--scheduler fifo` for a controlled separate experiment. It does not change the default RR scheduler or priority from the baseline. `--nominal-sec 1..60` controls each benchmark duration; fault scenarios use the frozen plan.

### Verdict semantics

* Per-process runtime `0`: timing window completed cleanly; `1`: runtime hard guard/plant error (expected for specific fault scenarios); `2`: timing nonconformance (expected for deliberate delays). A raw exit is NOT the integration test verdict.
* Campaign exit `0`: all selected functional tests complete, no unplanned timing failure and no proposed freshness finding detected.
* Campaign exit `1`: build/transport/evidence/functional failure.
* Campaign exit `2`: timing nonconformance or dispatch freshness finding (even if all current-contract functional tests passed). **Expected for this uncorrected architecture under certain delay tests.**
* Campaign exit `3`: coverage incomplete/inconclusive, e.g. strict mode stopped on natural jitter before its planned injection. Rerun targeted scenarios, do not mark as a pass. A functional failure takes priority over inconclusive; inconclusive takes priority over timing/freshness findings.

The verifier prints `functional`, `timing` and `dispatch` per scenario. `INJECTED_MISS_OBSERVED` is a successful fault stimulus, never normal timing qualification. Unexpected late wakes or late finishes on other releases remain timing failures; incidental jitter on the injected release cannot be isolated from the deliberate delay. `NOT_FULL_WINDOW` is an expected early exit, not a deadline-compliance test. `FINDING` identifies a stronger dispatch-time requirement not enforced by the frozen baseline. Do not waive it simply to obtain exit 0.

### Evidence

`evidence\v08\campaign_<timestamp>_<id>\` contains `campaign.json`, exact `run.sh`, `evidence_sha256.json`, and `results\` (all traces, logs, unit test evidence, copied binaries/script, `transport.json`, `verification.json`). The manifest records source and binary digests; binary round-trip comparison is not execution attestation. `results\verification.json` provides counts, failures, coverage and physical residuals. Archive the entire new campaign directory before modifying anything. Verify inventory before rerunning a checker:

```bat
python fi\check_integrity.py evidence\v08\campaign_YOUR_DIRECTORY
python fi\verify.py evidence\v08\campaign_YOUR_DIRECTORY\results
```

Replace `campaign_YOUR_DIRECTORY` with the actual name printed in CMD. Reverification rewrites `verification.json`, so archive original evidence first. To send the full evidence, ZIP the campaign folder (not the whole project or older campaigns). The original console output alone is insufficient to audit step-by-step behaviour.

## Host testing and optional reference replay

`python scripts\host_verify.py` remains the Windows GCC component + five mutation suite from v0.7.1. Native POSIX runtime and orchestration can be exercised on Linux with `python fi/run_target.py --local --reps 1 --seed 1 --baseline-trials 0`; this builds the same source but uses SCHED_OTHER and is not QNX timing evidence. `python fi/test_oracle.py <host fixture directory> --seed 1 --out negative_controls.json` executes the trace-corruption tests and a temporary compiled arbitration-bypass mutant (POSIX only for compiled mutant). The separate host evidence ZIP contains direct fixtures named `<scenario>_*` for this command.

For MATLAB reference comparison, after the Python audit, in MATLAB use:

```matlab
addpath('C:\QNX\EVG_QNX_RT_Application_v0.8\mil')
replay_target_trace('C:\QNX\EVG_QNX_RT_Application_v0.8\evidence\v08\campaign_YOUR_DIRECTORY\results')
```

`mil/reference` contains exact selected files from the original MATLAB v0.4.0 archive. This optional replay adapter has not been executed because MATLAB/Octave is unavailable in the authoring environment. It checks reference RHS/one-step diagnostics and accumulated MATLAB trajectory; it is not an independent experiment or physical-model validation. Preserve the MATLAB report separately from the original hashed evidence. Do not treat the adapter's presence as a passed MIL gate.

## Key limitations

No live JEV receiver, serializer, actual sensor/actuator interface, physical BMS, wheel-speed dynamics, or physical HIL in this release. Injection is at simulated software boundaries; 25 ms sleeps represent intentional delay, not actual scheduler fault reproduction. All 56 plant parameters remain the frozen assumptions. Every successful substep is checked against algebraic balances and the reference equations, not real measurements. Static FI buffers are pre-touched but not locked; added clock reads/copies alter timing. Baseline benchmarks help characterize the observation effect but do not establish WCET or causal timing superiority. The findings around wake-time vs dispatch-time freshness remain uncorrected; no safety certification or full deadline compliance claim.
