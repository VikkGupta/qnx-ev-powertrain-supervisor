# v0.6.2 candidate — 2026-12-03
- Added explicit guardian-ready timebase snapshot helper, local receipt freshness helper, boundary tests, and per-wake diagnostic counters.
- Preserved v0.6 plant, 100 Hz scheduler, skip-stale behaviour and timing acceptance.
- No guardian/JEV implemented. QNX target validation pending.

# Changelog

## v0.6 — slot-aware timing diagnostics
- Corrected inter-arrival jitter to subtract the scheduled separation derived from successive release-slot indices.
- Added rejection/counting of non-monotonic counter timestamps, non-monotonic slot indices and unrepresentable jitter samples.
- Added checked timespec conversion, counter-delta-to-nanosecond conversion and absolute-deadline advancement.
- Added overflow-safe stale-slot saturation at the `UINT64_MAX` boundary.
- Separated completed plant batches from valid batch timing samples; invalid timing observations are counted and excluded from distributions.
- Replaced `assert()`-based schedule tests with explicit checks and expanded the suite to cover gaps, signs, ordering and arithmetic boundaries.
- Preserved the native C plant equations, API, input/state ordering, integration step, 100 Hz release cadence, SCHED_RR policy and no-catch-up diagnostic policy.

## v0.5
- Preserved v0.4 native C plant and timing instrumentation.
- Added `--mode strict|diagnostic`; strict remains the default.
- Added diagnostic continuation over a fixed requested schedule window.
- Diagnostic mode skips stale release slots and never performs catch-up bursts.
- Added scheduled-slot accounting and absolute-jitter histogram.
- Diagnostic mode reports timing misses and returns exit code 2 when acceptance criteria are not met.
- No changes to plant equations, inputs, states, parameters, or 1 ms integration step.

## v0.4
- Added QNX `ClockCycles()` elapsed timing.
- Added `CLOCK_THREAD_CPUTIME_ID` measurement.
- Added wake-to-wake inter-arrival jitter statistics.
