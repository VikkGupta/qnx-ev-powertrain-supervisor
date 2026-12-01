# v0.4.3 adversarial / monkey-test report

**Test:** EV14 deterministic monkey test
**Seed:** `0x4d4f4e4b45593331`
**Scope:** Offline C API, CLI argument and CSV-validator tests. No QNX service or physical actuator connection.

## Execution summary

| Test layer | Result |
|---|---:|
| C API checks | 87 total; 79 expected behaviours passed; 8 findings |
| Deterministic bounded-random system inputs | 1,000 cases completed; finite state/telemetry and SOC envelope maintained |
| CLI malformed/bounds cases | 11 cases; 5 valid reject checks passed, 6 findings |
| CSV corruption cases | 10 cases; 6 validator expectations passed, 4 findings |
| Overall | 22 grouped cases; 12 expectations passed; 10 expectation failures; 18 recorded findings |
| Compiler/sanitizer | GCC host execution passed; Clang 17 AddressSanitizer + UndefinedBehaviorSanitizer run completed without sanitizer diagnostics |

The C API test harness completed 87 checks (79 pass and 8 findings). The Python orchestrator completed 22 grouped cases and returned exit code 2 because it detected findings. This is an intentional non-clean gate, not a harness crash.

## Findings

### C API / model validation

1. `ev14_params_validate` accepts NaN `cg_height_m`.
2. `ev14_params_validate` accepts NaN `suspension_friction_N[FL]`.
3. `ev14_state_validate` is finite-only for state magnitudes; an absurd finite speed such as `1e300 m/s` passes.
4. `ev14_motion_assess` does not reject NaN in `max_longitudinal_accel_mps2`.
5. `ev14_powertrain_params_validate` accepts NaN `initial_temperature_c`.
6. `vehicle_motion_system_step` does not validate `road_height_m[0]` before changing powertrain state. A NaN road-height eventually causes a plant-step error after the powertrain state has already advanced; rejection is not atomic.
7. `vehicle_motion_system_step` accepts a finite steering request beyond the configured road-wheel limit and clamps it downstream. The CLI rejects the same input. Choose and document one API/CLI policy.
8. The integrated API accepts `road_friction = 10.0`, although the CLI enforces a maximum of 1.5. Align the public API's bounds with the accepted operating envelope.

### CLI parsing

9. A non-numeric initial-speed token silently falls back to the default speed.
10. NaN steering silently falls back to the default steering.
11. Infinite accelerator silently falls back to the default accelerator.
12. Negative-infinite brake silently falls back to the default brake.
13. NaN road friction silently falls back to default friction.
14. An unexpected extra CLI argument is ignored.

Malformed numeric tokens should normally be rejected explicitly rather than converted to defaults without warning. The extra-argument behavior should also be made explicit.

### CSV validation

15. An invalid `motion_mode` value (`FLYING`) is accepted.
16. An invalid `motion_verdict` value (`99`) is accepted.
17. A malformed integrity flag (`NOT_HEX`) is accepted.
18. An unsupported `schema_version` (`999`) is accepted.

The telemetry validator should validate the schema version, allowed enum values, and hexadecimal flag encoding in addition to numeric finiteness and selected bounds.

## Positive results

- Null-pointer guards passed for the tested APIs.
- NaN/Inf on the explicitly validated vehicle input channels was rejected by `ev14_evaluate`.
- Outsize finite torque and brake commands were bounded by the plant's local torque caps in the tested case.
- RK4 rejected zero, NaN and oversized time steps, preserving the state on rejected time steps.
- Invalid accelerator/brake/motor-speed/timestep inputs were rejected by the powertrain API without mutating its state in the tested cases.
- NaN SOC and pack-temperature states were rejected without mutation in the tested cases.
- 1,000 seeded bounded-random integrated input cases completed with finite state/telemetry and SOC inside the configured operating envelope.
- CSV validator correctly rejected missing required columns, NaN numeric signals, sequence gaps, SOC outside its operating envelope, and pack voltage outside the expected 800-V-class range.

## Recommended remediation before v0.5

1. Add complete finite/range validation for all vehicle and powertrain parameter fields consumed by calculations.
2. Validate every `vehicle_motion_input_t` field (including all four road-height values) before any system state is modified. Prefer transactional step semantics: compute into local copies, commit state only after the whole step succeeds.
3. Add documented physical bounds for state magnitudes and environment inputs; do not rely on `isfinite` alone for finite-but-absurd values.
4. Align API and CLI steering/friction bounds and decide whether out-of-range actuator requests are rejected or clamped.
5. Make CLI numeric parsing strict: reject malformed, NaN/Inf and extra arguments rather than substituting defaults.
6. Harden CSV validation for schema version, modes, verdict values and hexadecimal flags.
7. Re-run the same deterministic suite under MSVC, GCC, Clang sanitizers and on the QNX x86_64 target after fixes.

## Evidence boundary

The recorded execution in this report is from the current host GCC/Clang environment. MSVC and QNX monkey-test runs remain to be executed on the user's Windows/QNX setup. The prior v0.4.3 QNX functional scenarios remain separate evidence; this report does not upgrade them to adversarial QNX validation.
