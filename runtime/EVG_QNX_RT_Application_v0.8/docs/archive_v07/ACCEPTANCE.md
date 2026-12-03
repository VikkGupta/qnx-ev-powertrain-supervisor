# v0.6 Acceptance Criteria

## Build
- QNX SDP 8.0 `qcc -Vgcc_ntox86_64` build exits 0.
- No compiler warnings under `-Wall -Wextra -Werror -pedantic`.
- Host strict-warning build is a development check only, not QNX evidence.

## Slot accounting and release behaviour
- Requested schedule window is accounted for as completed batches + skipped slots.
- No stale plant batches are executed back-to-back.
- Every executed OS cycle performs exactly ten native plant steps.
- Plant input remains held constant across the ten substeps.
- Missed slots, late releases, batch overruns and invalid timing observations are reported separately.

## Slot-aware jitter
- Expected wake separation is `(current_release_slot - previous_release_slot) * 10 ms`.
- Consecutive slots, one skipped slot and multiple skipped slots produce the correct expected separation.
- Positive, negative and zero jitter are represented correctly.
- Repeated/backwards counter timestamps and non-increasing slot indices are rejected.
- Slot-period multiplication, counter-to-nanoseconds conversion and signed jitter conversion are range-checked.
- Rejected samples do not enter jitter percentiles or histograms and are counted.

## Schedule arithmetic tests
- Exact stale-slot boundaries are covered.
- Stale-slot `UINT64_MAX` boundary saturates instead of wrapping.
- Normalized `timespec` conversion rejects invalid nanoseconds and seconds-to-nanoseconds overflow.
- Absolute-deadline multiplication/addition overflow is rejected.
- Counter wraparound is rejected as non-monotonic.
- Tests use explicit pass/fail checks and remain active with `NDEBUG`.

## Timing sample accounting
- `valid inter-arrival intervals + invalid inter-arrival observations = max(release observations - 1, 0)` for a completed run.
- `valid batch timing samples + invalid batch timing observations = completed batches` for a completed run.
- Invalid samples are excluded from timing distributions.
- Any missed slot/deadline/overrun/invalid timing sample causes timing-acceptance failure (exit code 2), even if the diagnostic observation window completes.

## QNX runtime verification
- Build using actual QNX SDP 8.0 environment.
- Run all schedule-math tests on QNX.
- Repeat at least three independent 30-second diagnostic runs without continuous `pidin` monitoring.
- Preserve full console logs and process exit codes.
- Compare against v0.5 under consistent test conditions.

## Strict-mode behaviour
- Stops at first wake >= one full 10 ms period late.
- Stops if a batch reaches/passes its next absolute release.
- No catch-up bursts.

## Not acceptance criteria
- Hard-real-time guarantee.
- Physical ECU performance.
- 1 kHz independently scheduled OS task.
- Guardian or JEV integration.
- Functional-safety qualification or production readiness.
