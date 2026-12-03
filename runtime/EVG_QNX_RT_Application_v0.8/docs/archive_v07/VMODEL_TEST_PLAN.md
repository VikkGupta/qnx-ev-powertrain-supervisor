# EVG v0.6.2 V-model verification plan — pre-guardian baseline

## Scope and evidence levels
- **Unit / host (H)**: strict C99 GCC build; plant API, invalid inputs, timebase and schedule tests. Host results are not QNX target proof.
- **Unit / QNX (Q)**: QNX SDP cross-build, 62 schedule arithmetic tests and 18 guardian-time helper tests.
- **Integration / QNX (I)**: 100 Hz release loop, ten 1 ms native-C plant steps per executed batch, snapshot accounting and timebase separation.
- **System / QNX (S)**: three independent 30 s trials with **zero** missed releases, overruns or invalid timing observations for timing acceptance. Do not waive on VMware.
- **Validation / physical vehicle (V)**: out of scope; neither MATLAB numerical parity nor physical fidelity is established by these tests.

## Traceability matrix
| Requirement | Acceptance criterion | Test evidence | Level | Status before execution |
|---|---|---|---|---|
| EVG-PL-001 | Default C plant initializes, state finite | PLANT-001/002/009/018/019 | H | Pending |
| EVG-PL-002 | Exactly 1 ms Euler step, output is pre-step state | PLANT-003 to 008 | H | Pending; checks integration, not physics |
| EVG-PL-003 | Invalid NaN/Inf/domain input rejected without state advance | PLANT-010 to 015, 020/021 | H | Pending |
| EVG-PL-004 | Uninitialized/null API calls fail | PLANT-016/017 | H | Pending |
| EVG-PL-005 | Nominal 1000-step plant run completes | PLANT-023 | H | Pending; not a WLTC test |
| EVG-SCH-001 | Overflow, boundaries, monotonicity and slot jitter arithmetic | `test_schedule_math` 62 tests | H + Q | Pending |
| EVG-TIME-001 | Local monotonic advice age and snapshot math | `test_guardian_time` 18 tests | H + Q | Pending |
| EVG-RUN-001 | Slots = completed batches + skipped slots | VM-RUN-001 | I | Pending |
| EVG-RUN-002 | Substeps = 10 x batches; simulated time = 0.01 x batches | VM-RUN-002/003 | I | Pending |
| EVG-RUN-003 | Snapshots, late counters and timing samples reconcile | VM-RUN-004 through 009 | I | Pending |
| EVG-RUN-004 | No batch overrun or invalid samples | VM-RUN-010/011 | I | Pending |
| EVG-SYS-001 | No missed release, no overrun, no invalid timing in **all 3** runs | VM-SYS-001/002 | S | Pending; historically fails |
| EVG-GUARD-001 | Guardian is sole torque authority, rejects invalid/stale advice | Not implemented | Future v0.7 | NOT TESTABLE |
| EVG-JEV-001 | JEV cannot bypass guardian | Not implemented | Future integration | NOT TESTABLE |
| EVG-VAL-001 | Numerical parity against independent MATLAB reference | No golden reference in this package | V | NOT VERIFIED |

## Execution
1. Extract ZIP to `C:\QNX\EVG_QNX_RT_Application_v0.6.2`.
2. QNX SDP environment must be active. From Windows CMD run `scripts\vmodel_qnx.cmd` (prompts for SSH passwords). Script builds, deploys, executes target unit suites and runs three independent diagnostic windows. If the script exits 2, **this is a genuine failed acceptance result**, not necessarily a script fault.
3. Run `python scripts\vmodel_verify.py --host --logs evidence\vmodel\qnx` on a Windows machine with GCC on PATH, or run `--logs` alone to avoid requiring GCC.
4. Review `evidence\vmodel\vmodel_results.json`, the three QNX logs and source SHA-256 fingerprints. Commit the evidence separately if appropriate.

## Test limitations and anti-circularity
- The report parser independently computes accounting equalities and checks printed counters, but cannot independently verify the timestamps from raw QNX kernel traces. The report's two lateness values originate from the same runtime; their agreement is an **internal consistency check**, not independent timing measurement.
- PLANT-008 compares the public RHS with the public Euler integrator; they may share a physics defect. MATLAB golden-vector parity and analytical physics tests remain separate future requirements.
- Tests do not inject QNX OS scheduling faults; timing misses observed in the VM are not deterministic regression stimuli.
- Unit test counts are not coverage metrics. No statement of ISO 26262 compliance, hard real-time guarantees or physical validation is justified.
- `test_plant_vmodel.c` tests the existing plant only. It does not add guardian logic or JEV interfaces.
- Exit code `2` from the runtime means the diagnostic window completed with unmet timing acceptance; the batch runner intentionally captures it in the log while continuing to the next independent trial.
