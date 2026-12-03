# v0.8 QNX fault-discovery baseline — 2026-12-03

This status supplements the original, unmodified README (which predates QNX execution). Not an accepted system or a production controller. Do not use the FI executable on physical hardware.

- QNX cross-build and component suites: 155/155 assertions reported passing.
- 57/57 scenario types passed the original functional contract; 58 complete instrumented runs including nominal benchmark.
- 74,652 successful integration steps, 74,660 attempts, 7,480 release records, 21 skipped slots.
- Timing: {'FAIL': 5, 'PASS': 32, 'NOT_FULL_WINDOW': 14, 'INJECTED_MISS_OBSERVED': 7}. Ordinary uninstrumented benchmark also failed timing.
- Five dispatch-freshness finding scenarios: advice_ttl_exact, advice_expire_dispatch, overrun_diag, overrun_strict, dispatch_delay. 40 nonzero late dispatches and 20 expired-advice dispatches, 10 overlapping (50 unique invocations across five batches). Strengthened authorization acceptance NOT MET.
- First campaign exhausted the ~63 MiB guest data filesystem. Remaining scenarios completed in four smaller campaigns; initial incomplete entries are excluded, not waived. Do not run full campaigns on this small partition without bounded storage management.
- Full raw evidence remains off Git. QNX_TARGET_SUMMARY.json records original archive names and hashes, per-run archived verdicts, and source/binary hashes. All 362 evidence inventory entries verified against archived bytes; all 27 source digests per campaign match this frozen source; all seven binary digests per campaign match archive contents. This is traceability, not execution attestation.

Next: v0.8.1 storage-aware runner; v0.8.2 shared dispatch authorization/freshness correction; v0.8.3 integration regression. No live JEV receiver yet. Model domain remains vx >= 0.5 m/s, no wheel slip/inertia or real BMS, no physical HIL, no experimental calibration, no hard real-time claim.

Read [Person B handover](JEV_PARALLEL_DEVELOPMENT.md) before integrating. Existing source and build scripts are unchanged.
