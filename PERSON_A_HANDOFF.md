# Person A handoff — v0.4.4

## Current release

- Release: `0.4.4`
- Scope: robustness hardening of the integrated EV14 vehicle-motion system.
- Nominal vehicle and EV14 powertrain parameters are unchanged from v0.4.3.
- Original low-voltage v0.4 legacy services remain separate and unchanged.

## Main source changes

- Complete finite and physical-range checks for EV14 vehicle/powertrain parameter sets.
- Broad physical bounds for EV14 state and motion-limit validation.
- Transactional `vehicle_motion_system_step()`: failed steps leave system state and output telemetry unchanged.
- Consistent API bounds for road-wheel steering, friction, grade, bank and road height.
- Strict CLI parser rejects NaN, infinity, partial/non-numeric strings and extra arguments.
- Strict schema-v1 CSV validator checks exact header, row width, schema, enums and known flag masks.
- Deterministic monkey harness returns a non-zero exit if findings remain.

## Host validation

- 141/141 existing regression assertions passed under GCC and Clang.
- 49 parameter-register consistency checks passed.
- Four integrated manoeuvre scenarios passed.
- C API monkey: 89/89, zero findings.
- CLI adversarial cases: 11/11 passed.
- CSV adversarial cases: 11/11 passed.
- Clang ASan/UBSan and static analysis completed without diagnostics.

## QNX work remaining

The v0.4.3 QNX baseline reproduced eight C API robustness findings. The v0.4.4 code has not yet been built or run on QNX. Use QNX Local Terminal to run `build.cmd`, then `build_qnx_monkey_test.cmd`. Deploy `build/vehicle_motion_monkey` and `build/vehicle_motion_system` to the VMware target. Require the monkey executable to exit 0 with 89/89 checks and zero findings; then run the same manoeuvres and compare the schema-v1 CSV with the host datasets.

## Acceptance boundary

Do not tag/merge v0.4.4 or start v0.5 acceptance until QNX build/runtime and host–QNX correlation evidence are reviewed. This remains a generic simulation model, not an OEM-calibrated, hard-real-time or safety-certified system.
