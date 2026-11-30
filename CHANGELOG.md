# Changelog

## 0.4.1 — Vehicle-motion requirements and interface design baseline

**Release type:** documentation and architecture-baseline update. This is not a new executable implementation.

### Added

- `docs/vehicle_motion_srs_v0.1.docx`: detailed system requirements and interface design for the proposed QNX Vehicle Motion & Powertrain Supervisor.
- `docs/vehicle_motion_design_baseline_v0.1.md`: concise, reviewable summary of the selected architecture, major interfaces, boundaries and open decisions.

### Architecture decisions captured

- Seven mechanical degrees of freedom: longitudinal velocity, lateral velocity, yaw rate, and four individual wheel rotational speeds.
- Dual-motor AWD: one front-axle motor and one rear-axle motor, each through a fixed reduction and open differential.
- Four individually represented friction-brake actuators.
- Steering-wheel angle as the initial driver steering command. Steering-wheel torque/EPS dynamics are deferred.
- Combined longitudinal/lateral tire-force constraint and a transparent initial tire model.
- Coordinated TC, desired-yaw-rate calculation, brake-based AYC, front/rear axle torque distribution, regenerative braking and friction-brake blending.
- Common actuator-allocation interface and independent front/rear motor plus shared battery limit revalidation.

### Explicitly unchanged

- All runnable C source files and existing v0.4 build scripts are retained unchanged from the v0.4.0 snapshot.
- Current QNX IPC remains **protocol version 3**.
- The 7-DOF plant, dual-motor implementation, TC, AYC, torque distribution, regenerative braking and new protocol-v4 interfaces are **requirements/design only**; they are not implemented by this package.
- The validated v0.4.0 nominal runtime and test evidence are not reclassified as validation of the future vehicle-motion functions.

### Compatibility and migration

Do not mix existing protocol-v3 executables with future protocol-v4 executables. When implementation begins, migrate all three QNX processes and their message structures together, then rebuild and retest the complete application.

The committed v0.4.0 baseline should remain preserved. Implement the next software increment on a separate feature branch created from that baseline after the design decisions and interface contract are reviewed.
