# Changelog

## 0.4.4 — EV14 robustness hardening

### Added / changed
- Complete finite and physical-range validation for EV14 vehicle/powertrain parameter sets and vehicle states.
- Transactional integrated control update: a rejected step leaves system state and output telemetry unchanged.
- Consistent API bounds for road-wheel steering, road friction, grade, bank and individual road heights.
- Strict CLI parsing rejects NaN, infinity, malformed/partial numeric tokens and unexpected extra arguments.
- Strict schema-v1 CSV validation checks exact 66-column header/order, schema version, enums, hexadecimal flags and known bit masks.
- Deterministic monkey gate now exits non-zero when C API findings remain.
- 89 C API probes, 11 CLI probes and 11 CSV validator cases are part of the host acceptance workflow.

### Validation evidence
- GCC and Clang host regression: 141/141 existing assertions passed.
- 49 selected C defaults match the nominal EV14 JSON register; nominal vehicle and powertrain parameters are unchanged.
- Four integrated manoeuvre scenarios and all 89 C API, 11 CLI and 11 CSV monkey expectations passed on the host.
- Clang AddressSanitizer/UndefinedBehaviorSanitizer and static analysis completed without diagnostics.
- MSVC and QNX v0.4.4 build/runtime remain pending user-side verification. The v0.4.3 QNX baseline reproduced the same eight C API findings as the host baseline.

### Scope boundary
- This release hardens input handling and fault containment; it does not change the EV14 nominal model equations or parameter calibration.
- No physical-vehicle correlation, hard-real-time performance, ASIL capability or ISO 26262 compliance is claimed.


## 0.4.3 — Integrated EV14 vehicle-motion system

### Added
- Integrated single-process EV14 vehicle-motion executable (`vehicle_motion_system`).
- EV14-specific 700 V / 120 Ah battery and dual-motor AWD powertrain model using the v0.1 parameter register.
- Front/rear motor torque, speed and power limits; signed battery current/power model; regen limits and friction-brake blending.
- Steering and friction-brake actuator lag/rate limits.
- EV14-specific independent battery observer and motion-mode arbitration.
- 100 Hz integrated CSV telemetry schema and QNX-to-Windows SCP fetch script.
- Offline integrated HTML dashboard with embedded host reference data and QNX CSV import.
- Parameter consistency, telemetry schema checks and new integrated powertrain/supervisor/system host tests.

### Preserved
- Existing v0.4 powertrain model and integrity observer remain unchanged and retain their original low-voltage illustrative parameter set.
- Standalone 14-DOF model and v0.4.2 test suites remain available.

### Validation
- Host regression: 141 assertions passed across six suites.
- Parameter register consistency: 49 selected C defaults match the JSON register.
- Host integrated reference run: 300 records / 3 seconds, 1 kHz plant integration and 100 Hz control logging; CSV schema validation passed.
- Subsequent QNX x86_64 validation (1 Dec 2026): the integrated executable completed 10 s / 1,000 supervisory rows / 10,000 physics steps in both straight-acceleration and steering-acceleration cases; CSV files contained 1,001 lines and passed the schema-v1 validator after transfer.
- Host–QNX correlation compared 1,000 aligned records per scenario; final values and categorical outputs matched, and reported numerical differences were at floating-point round-off scale (largest displayed residual difference approximately 2.91e-11 W). No categorical mismatches were reported.
- The v0.4.3 QNX C API monkey baseline reproduced 8 findings in 87 checks (79 passed); the v0.4.3 C harness nevertheless returned exit code 0, corrected in v0.4.4.

### Scope boundary
- v0.4.3 integrated EV14 operation is one process. It is not connected through the original v0.4 protocol-v3 IPC services.
- Dashboard telemetry uses a QNX-generated CSV file copied by SCP; live streaming is deferred.
- No real-vehicle correlation, hard-real-time performance or functional-safety certification is claimed.

## 0.4.2 — 14-DOF full-car model implementation

**Release type:** new standalone vehicle-dynamics implementation plus architecture/specification update.

### Added

- `common/ev14_model.h` and `src/ev14_model.c`: portable C11 14-DOF model, parameter/state validation, tire/suspension/powertrain dynamics, RK4 integration and trajectory-point feasibility gate.
- `src/vehicle_dynamics_14dof.c`: standalone open-loop scenario runner with CSV-like logging.
- `tests/test_ev14_model.c`: host tests for parameter closure, equilibrium, drive/brake response, steering/yaw/roll, pitch, bump/heave, tire friction saturation, input validation, trajectory verdicts and multi-step stability.
- Nominal parameter register copied into `parameters/` in Markdown, CSV and JSON formats.
- `docs/vehicle_motion_architecture_v0.2.md`, `docs/ev14_model_implementation.md`, `docs/v042_validation.md` and `docs/vehicle_motion_srs_v0.2.docx`.
- Host test and QNX build scripts updated to include the EV14 subsystem.

### Architecture decisions

- Supersede the prior 7-DOF planar design with 14 mechanical coordinates: six sprung-body motions, four unsprung vertical motions and four wheel spins.
- Use a single sprung rigid body, four independent unsprung corner masses and fixed hard-point geometry.
- Use an initial transparent linear combined-slip tire model bounded by a friction circle.
- Retain dual front/rear motors with one open differential per axle; motor torque is split equally left/right on each axle.
- Include a trajectory feasibility gate for steering curvature, combined acceleration/friction and continuity.
- Keep the 14-DOF module standalone and portable; do not silently migrate the legacy protocol-v3 processes.

### Explicitly unchanged / not claimed

- Legacy `vehicle_plant`, `powertrain_limits`, `vehicle_supervisor`, `evps_model.c`, `evps_integrity.c` and `EVPS_PROTOCOL_VERSION == 3` are retained from v0.4.1.
- The new EV14 module is not integrated into legacy QNX IPC in this release.
- The new nominal 700 V / 84 kWh parameter baseline is not used by the legacy 330–380 V battery plant.
- Host tests do not establish QNX target runtime correctness, hard-real-time timing, vehicle model correlation, ISO 26262 compliance or ASIL capability.

## 0.4.1 — Vehicle-motion requirements and interface design baseline

Documentation/design-only increment. Introduced an initial 7-DOF planar design and a future protocol-v4 proposal. This 7-DOF model proposal is superseded by the v0.4.2 14-DOF architecture.

## 0.4.0 — Cross-domain integrity engine

Added a supervisor-owned independent battery thermal observer, five physical residuals, persistence tracking and host integrity tests. Current IPC protocol v3.
