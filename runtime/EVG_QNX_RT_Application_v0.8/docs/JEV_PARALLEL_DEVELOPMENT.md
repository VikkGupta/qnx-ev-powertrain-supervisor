# Person B / JEV: parallel work contract (v0.8 baseline)

## Goal and scope
Develop an offline, asynchronous advisory pipeline that proposes restrictive front and rear motor-shaft torque magnitude caps. The C guardian is the sole control authority. No live IPC receiver exists yet; a transport/schema below is a proposed logical contract, not a deployed protocol. Do not write to the plant or make AI a prerequisite for the 100 Hz loop. Do not change the guardian, runtime or calibration on the AI branch without agreement.

## Existing C interface (common/evg_guardian.h)
| Field | C type | Meaning |
|---|---|---|
| front_limit_nm | double | finite nonnegative front magnitude cap, Nm |
| rear_limit_nm | double | finite nonnegative rear magnitude cap, Nm |
| sequence | uint64_t | nonzero increasing sequence per session |
| receipt_monotonic_ns | uint64_t | receiver-local monotonic timestamp; never use remote Python clock or simulated time |
| session | uint32_t | nonzero matching guardian session; reset coordinated with receiver |
| present | int | advice available boolean |

Sender should generate caps and sequence/session; receiving C side must stamp receipt on first valid reception, preserve it for duplicate immutable messages, and not refresh lifetime on retransmission. Do not serialize native struct bytes across processes: padding, alignment and byte order are not a wire protocol. Agree on versioned explicit serialization later. For now use offline logical messages and fixtures.

Authority: local 150/180 Nm magnitude caps; signed driver demand (positive propulsion, negative regeneration); accepted advice can only reduce caps. Torque magnitude increases at most 20 Nm per executed batch; reductions immediate, sign reversal through zero. SOC <=0.10 or >=0.95 and temperature >=60 C inhibit both torques; invalid mandatory inputs rejected. TTL 100 ms inclusive at wake in v0.8. Missing/invalid/stale advice falls back to local bounded demand; not necessarily zero. Current dispatch freshness is known nonconforming (see QNX_TARGET_STATUS.md); don't interpret advice acceptance as safe dispatch. `advice_applied` means accepted by guardian, not that nonzero torque was necessarily applied. No requirement yet for AI inference frequency; evaluate latency and TTL budget with measurement, not assumption.

## Data contract
Read docs/TRACE_CONTRACT.md and common/evg_plant.h. `release.csv` has 40 fields, `steps.csv` 71 fields. Join on run identity + slot, not just row number. Step attempts include rejected steps, so use status and tick before/after. `pre0..7` / `post0..7` / `sample0..7` state order: vx, vy (m/s), yaw rate rad/s, X/Y m, heading rad, SOC fraction, temperature degC. `d0..31` exact enum order in evg_plant.h. Diagnostics refer to pre-step state. `plant_f/r` is actual signed plant input, not actual delivered motor torque (d13/d14). All timestamps are target-local monotonic ns, use integers, never float-convert large timestamps. `dispatch_ns` is measured immediately before plant invocation, not physical actuation. Skipped slots create no simulated time. NaN/Inf are deliberate in fault cases. Four small QNX trace fixtures in `docs/jev_fixtures/` are byte-exact copies, not representative training datasets. Preserve raw fixtures.

## Work packages and acceptance
1. Parser/schema: ingest both trace types; validate required fields, finite values where required, units, slot/tick continuity and terminal handling. Test missing columns, truncated/duplicate records, NaN/Inf and timestamp precision. Explicitly classify rejected attempts rather than dropping all fault data.
2. Feature extraction: define observable inputs available to eventual JEV at decision time; separate simulator-only ground truth and future diagnostics to prevent leakage. Aggregate to causal windows without mixing runs or skipped slots. Provide feature dictionary and units.
3. Deterministic reference advisor: propose finite nonnegative caps, no authority expansion; compare with no-advice and conservative rule-based baseline. Define task objective and matched operating conditions before claiming energy benefit. No reward from reduced energy at reduced speed/work alone.
4. Offline AI prototype: compare to the deterministic reference using held-out scenarios/seeds; record error, out-of-envelope suggestions, inference time distribution, timeout and missing/invalid output. Do not label guardian outputs as optimal training targets. Test invalid/stale/replayed/duplicate/mutated logical messages, out-of-order results, session changes, timeout and recovery.
5. Integration preparation: document proposed wire schema and version, asynchronous nonblocking adapter, local receipt policy, sequence/session handling, failure/fallback policy, and evidence. Live IPC and integration into the runtime are deferred until corrected dispatch authorization is verified. Person A owns that corrective path.

Deliverable: Python source, automated tests, reproducible commands, dependency list, feature/interface docs and evaluation report. Report actual results and limitations. Keep large traces, model weights, generated results and credentials out of Git; use separate controlled artifacts. Do not merge your experimental branch into main as a system release.
