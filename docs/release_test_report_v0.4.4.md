# v0.4.4 release test report

**Test date:** 1 December 2026
**Source baseline:** v0.4.3, commit `ce66ae8` in the user's canonical Git repository
**Release type:** EV14 robustness hardening; vehicle/powertrain parameter values unchanged.

## Host evidence in the authoring environment

- Legacy physical-model tests: 21/21 passed.
- Legacy integrity tests: 16/16 passed.
- EV14 vehicle model tests: 39/39 passed.
- EV14 powertrain tests: 35/35 passed.
- EV14 supervisor tests: 11/11 passed.
- Integrated vehicle-motion tests: 19/19 passed.
- Total existing regression assertions: 141/141 passed.
- Parameter consistency: 49 selected C defaults matched the v0.1 JSON parameter register.
- Four host manoeuvres passed: nominal steering/acceleration, straight acceleration, regenerative braking and low-friction turn.
- C API monkey test: 89/89 passed, zero findings, fixed seed `0x4d4f4e4b45593331`.
- CLI adversarial cases: 11/11 expected rejections.
- CSV adversarial cases: 11/11 expectations passed (baseline accepted, malformed cases rejected).
- Clang AddressSanitizer + UndefinedBehaviorSanitizer C monkey run: completed with zero diagnostics.
- Clang static analysis of the five integrated C translation units: no diagnostics.
- Dashboard regenerated from the strict schema-v1 host reference CSV.

## Important test correction

The monkey harness now returns exit code 2 when C API findings remain. In v0.4.3, the same harness returned zero even when it printed findings; v0.4.4 makes the process exit status agree with its acceptance result.

## QNX status

The v0.4.3 QNX baseline reproduced the same eight C API findings previously seen on the host. The v0.4.4 QNX build and runtime have **not yet been executed**. QNX SDP 8.0 compilation, target monkey harness, integrated scenario runs, QNX CSV validation and host–QNX correlation remain pending user-side acceptance tests.

## Evidence boundary

These are software tests against the nominal generic EV14 simulation model. They do not establish physical vehicle correlation, hard-real-time performance, ASIL capability or ISO 26262 compliance.
