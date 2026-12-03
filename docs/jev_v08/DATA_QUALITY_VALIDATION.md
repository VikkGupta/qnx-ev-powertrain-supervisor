# JEV v0.8 cross-file data-quality validation

## Purpose

Structural parsing checks each CSV independently. Cross-file validation checks whether the release records and the plant-step attempts tell a consistent story.

Run from the repository root:

```powershell
python scripts/jev_v08/validate_v08_trace_quality.py --scenario nominal_r01
```

Available local scenarios:

```text
nominal_r01
advice_valid_r01
advice_expire_dispatch_r01
partial_fault_r01
```

## Checks implemented

| Check | Current rule |
|---|---|
| Release-step matching | Every slot containing a plant-step attempt must exist in the release trace. |
| Substep ordering | Attempts within a slot must have substep IDs `0, 1, 2, ...` with no gap or reordering. |
| Successful-step count | A plant-step attempt is currently counted as a completed simulation step when `tick_after - tick_before == 1`. The resulting count must equal `release.steps`. |
| Attempt tick continuity | The next attempt's `tick_before` must equal the preceding attempt's `tick_after`. |
| Release tick boundaries | The first and last step tick values must match the release-level `tick_before` and `tick_after`. |
| Release tick progression | Release-level tick change must equal the number of completed simulation steps. |
| Skipped-slot accounting | Between consecutive recorded releases, the increase in the cumulative `skipped` counter must equal the number of missing slot IDs. |

The tick-increment criterion deliberately distinguishes an attempted plant call from a completed simulation tick. In the inspected partial-fault fixture, the final slot has six attempts (substeps 0–5), five completed ticks, and one attempt that does not advance the tick. The validator therefore expects `release.steps` to count completed steps, not attempts.

## Local evidence recorded on 3 December 2026

| Scenario | Release rows | Step-attempt rows | Result |
|---|---:|---:|---|
| `nominal_r01` | 100 | 1,000 | PASS |
| `advice_valid_r01` | 100 | 1,000 | PASS |
| `advice_expire_dispatch_r01` | 98 | 980 | PASS |
| `partial_fault_r01` | 11 | 106 | PASS |

The expired-advice fixture has a gap from slot 11 to slot 14; the cumulative skipped counter increases by two. The partial-fault fixture ends with six attempts and five completed ticks. Neither condition should be rejected merely because the data do not have ten successful steps for every release.

The complete local test suite reported **54 passed** after adding the six cross-file validator tests.

## Known limitations / next validation work

These are first-stage consistency checks, not a complete semantic or physical audit. Not yet checked:

- status-code semantics against the current authoritative plant header;
- physical ranges, units and plausibility of signal values;
- ordering and consistency of all monotonic timestamps;
- Guardian advice validity, expiry, replay and session behaviour;
- fault-injection labels against independently computed expected outcomes;
- causal availability of candidate features at the decision cutoff;
- updated 44/73 v0.8.3 trace schema.

Before treating the current rules as final, confirm the tick/status interpretation against the latest trace contract and plant header supplied by the runtime developer.
