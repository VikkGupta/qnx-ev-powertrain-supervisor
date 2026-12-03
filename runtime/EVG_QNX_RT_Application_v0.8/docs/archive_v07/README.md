# EVG QNX RT Application v0.6.2 candidate

Read `docs/V0.6.2_GUARDIAN_READINESS.md` first. This is a timing-interface preparation release for guardian v0.7, **not** guardian implementation or a timing-performance fix. Original v0.6 documentation follows.

# EVG QNX Real-Time Application v0.6 — Slot-Aware Timing Diagnostics

## Purpose

v0.6 preserves the v0.5 Path A runtime and native C plant while correcting the inter-arrival jitter reference when release slots are skipped.

- QNX OS release target: 100 Hz (10 ms absolute `CLOCK_MONOTONIC` schedule)
- Plant integration: 10 consecutive 1 ms native-C steps per OS release
- Scheduler default: `SCHED_RR`, inherited priority (currently 10 in the user's VM)
- No high-resolution-timer permission requested
- No file/CSV logging or network I/O in the timed loop
- Diagnostic missed-release policy: skip stale release slots; no catch-up bursts

This remains a **100 Hz scheduled task** performing ten 1 ms numerical integration steps. It is not a 1 kHz scheduled OS task.

## Why v0.6 exists

v0.5 measured the actual wake-to-wake interval but always subtracted one 10 ms period. That calculation was wrong whenever one or more scheduled release slots were skipped between executed observations.

For observations associated with scheduled slot indices `k_prev` and `k_now`, v0.6 calculates:

```text
expected_interval_ns = (k_now - k_prev) * 10,000,000
jitter_ns = actual_wake_interval_ns - expected_interval_ns
```

The slot index for an observation is the next scheduled release ordinal (`scheduled_slots + 1`) before its batch is executed. After a completed batch, the existing stale-slot policy advances the accounted slot count. Consequently, the next observation's slot index includes all deliberately skipped slots.

Example: observations in slots 100 and 102 have a 20 ms expected separation. An actual 19.9 ms separation is -0.1 ms jitter, not +9.9 ms.

## Changes in v0.6

1. Slot-aware inter-arrival jitter uses the difference between successive executed release-slot indices.
2. Counter readings must be strictly increasing for an interval to be accepted. Repeated, backwards or wrapped readings are rejected and counted; the current observation becomes the new baseline for the next pair.
3. Counter-delta conversion checks frequency and `uint64_t` range. Conversion separates whole seconds and fractional cycles to avoid an overflowing integer multiply.
4. Signed jitter conversion checks `int64_t` representability, including the `INT64_MIN` boundary.
5. Batch timing samples with invalid counter ordering, CPU-time ordering or conversion range are excluded from batch timing distributions and counted separately. Completed plant batches remain counted independently.
6. Absolute schedule deadline advancement checks multiplication and addition overflow.
7. Stale-slot counting saturates at `UINT64_MAX` instead of wrapping at its maximum boundary.
8. Schedule tests use explicit pass/fail checks rather than `assert()`, so tests remain active when `NDEBUG` is defined.

No plant equations, plant interfaces, state ordering, input ordering, integration step, scheduler policy, release frequency or guardian/JEV architecture were changed.

## Modes

### Strict (default)

```sh
./bin/evg_qnx_rt_app --duration-sec 30 --scheduler rr --mode strict
```

- Stops at the first wake at least one 10 ms period late.
- Stops if a batch reaches/passes its next absolute release.
- Never catches up by running stale batches.

### Diagnostic continuation

```sh
./bin/evg_qnx_rt_app --duration-sec 30 --scheduler rr --mode diagnostic
```

- Runs for the requested 10 ms release-slot window measured from the start.
- Executes at most one 10-substep batch for each wake it receives.
- After a late wake or a batch overrun, counts release slots that are already stale and advances the absolute schedule to the next future slot.
- Does not execute several batches back-to-back to recover missed time.
- Reports completed batches, skipped release slots, late-release events, batch overruns, invalid timing observations, wall time, simulated model time and timing distributions.
- Reports slot-relative jitter; skipped slots contribute to expected scheduled separation, not jitter.
- A diagnostic run with misses, overruns or invalid timing samples completes its observation window (when possible) but returns exit code 2.

Important: simulated model time is `completed batches × 10 ms`; it will lag the requested wall-clock window when slots are skipped. This is intentional and makes missed work visible. It is not a valid vehicle trajectory in real time after skipped releases.

## Metrics and interpretation

- `CLOCK_MONOTONIC`: absolute release deadline and wake lateness.
- QNX `ClockCycles()`: elapsed wall time and wake-to-wake intervals. QNX's x86_64 `cycles_per_sec` is documented as an estimate; converted values are diagnostic, not calibrated metrology.
- `CLOCK_THREAD_CPUTIME_ID`: thread CPU execution time.
- Inter-arrival jitter: actual counter interval converted to nanoseconds, minus `(current slot - previous slot) × 10 ms`.
- Invalid inter-arrival observations: counter ordering, slot ordering or checked arithmetic/conversion failures; excluded from jitter statistics and treated as timing acceptance failures.
- Invalid batch timing observations: batch counter ordering, CPU-time ordering or checked elapsed-time conversion failures; excluded from batch timing statistics and treated as acceptance failures.
- Elapsed-minus-CPU: residual that includes preemption/blocking and measurement overhead; it is not a pure scheduler-latency measurement.

The `CLOCK_MONOTONIC` resolution reported by the VM is 1 ms. Fine-grained release-lateness measurements from that clock must be interpreted accordingly. `ClockCycles()` provides finer elapsed measurements but its conversion frequency is approximate on x86_64.

## Build on Windows with QNX SDP 8.0

Open QNX-configured CMD:

```cmd
call "C:\Users\Vikunt\qnx800\qnxsdp-env.bat"
cd /d C:\QNX\EVG_QNX_RT_Application_v0.6
scripts\build_qnx_runtime.cmd

echo %ERRORLEVEL%
dir build\qnx\evg_qnx_rt_app
dir build\qnx\test_schedule_math
```

The build script compiles the runtime and checked schedule-math tests using `qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic`.

## Transfer and run

```cmd
ssh -o MACs=hmac-sha2-512 qnxuser@192.168.12.128 "mkdir -p /data/home/qnxuser/EVG_QNX_RT_Application_v0.6/bin"
scp -o MACs=hmac-sha2-512 build\qnx\evg_qnx_rt_app qnxuser@192.168.12.128:/data/home/qnxuser/EVG_QNX_RT_Application_v0.6/bin/
scp -o MACs=hmac-sha2-512 build\qnx\test_schedule_math qnxuser@192.168.12.128:/data/home/qnxuser/EVG_QNX_RT_Application_v0.6/bin/
ssh -o MACs=hmac-sha2-512 qnxuser@192.168.12.128
```

On QNX:

```sh
cd /data/home/qnxuser/EVG_QNX_RT_Application_v0.6
chmod +x bin/evg_qnx_rt_app bin/test_schedule_math
./bin/test_schedule_math
./bin/evg_qnx_rt_app --duration-sec 30 --scheduler rr --mode diagnostic
```

Run without concurrent `pidin` loops. Keep host workload reasonably stable and record the Windows/VMware conditions for each run. Capture each complete report and its process exit code.

## Recommended QNX acceptance sequence

1. Run the complete `test_schedule_math` executable on QNX.
2. Run three independent 30 s diagnostic trials under the same VM/host conditions.
3. Confirm each run's `scheduled slots = completed batches + skipped slots`.
4. Confirm `plant substeps = completed batches × 10`.
5. Confirm `valid intervals + invalid interval observations = max(release observations - 1, 0)`.
6. Confirm `valid batch timing samples + invalid batch timing observations = completed batches`.
7. Compare v0.5 and v0.6 using the same scheduled duration, scheduler policy, VM allocation and host load conditions.

Do not treat a diagnostic-window completion as a timing pass if any release slot was skipped, any deadline was missed, any batch overran, or any timing observation was invalid.

## Current limitations

- VMware timing results characterize this VM only; they do not establish hard-real-time performance on a physical ECU.
- `ClockCycles()` frequency is an estimated x86_64 diagnostic conversion, and VM vCPU/TSC synchronization remains an assumption.
- The 1 ms `CLOCK_MONOTONIC` resolution is not improved by the slot-aware jitter correction.
- No guardian task, virtual driver, WLTC player or JEV IPC is implemented.
- The 10 x 1 ms plant integration occurs in one 100 Hz task activation with held inputs; it is not an independently scheduled 1 kHz plant task.
