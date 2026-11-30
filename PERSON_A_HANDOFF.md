# Person A handoff — v0.4.1 design baseline

## What this package is

This package preserves the v0.4.0 QNX/C implementation and adds the vehicle-motion
requirements and interface design baseline. **v0.4.1 is a documentation/design
increment only.** The current executable source and QNX IPC protocol remain at
v0.4.0 / protocol v3.

The full requirements and interface document is:

`docs/vehicle_motion_srs_v0.1.docx`

A short navigation summary is:

`docs/vehicle_motion_design_baseline_v0.1.md`

## Selected design

- 7-DOF planar vehicle model: longitudinal velocity, lateral velocity, yaw rate,
  and four wheel rotational speeds.
- Dual-motor front/rear AWD: one motor per axle, each through a fixed reduction
  and open differential.
- Four individual friction-brake actuators.
- Steering-wheel angle as the initial driver steering command. Steering torque
  and EPS/column dynamics are deferred.
- TC, yaw reference, brake-based AYC, front/rear axle torque distribution,
  regenerative braking, friction-brake blending and a common deterministic
  actuator allocator.

**Hardware/control boundary:** two axle motors plus open differentials provide
front/rear torque distribution, not independently commanded left/right electric
wheel torque. Initial yaw-moment intervention is brake-based. Four-motor or active-
differential electric torque vectoring is outside this baseline.

## Version and compatibility

- Current runnable code: v0.4.0 behavior.
- Current `EVPS_PROTOCOL_VERSION`: 3.
- Proposed future interface: protocol v4, design only.
- Do not mix v3 and future v4 executables. Migrate and rebuild all three QNX
  applications together when protocol v4 is implemented.
- Preserve the validated v0.4.0 commit (`28e34ed` in the Person A branch).
- Begin implementation from a separate feature branch after the design/open
  decisions are reviewed and the interface contract is frozen.

## What is not implemented by this package

The 7-DOF vehicle plant, dual motor, four wheel-level dynamics, steering model,
TC, AYC, axle torque distribution, regenerative braking, friction-brake blending,
and protocol-v4 structures are not in the current C runtime. This package does
not claim these features have been built or tested.

## Existing v0.4.0 validation evidence

The v0.4.0 C implementation previously passed 21 physical-model and 16
integrity-engine host tests on the developer machine, built with QNX SDP 8.0
for x86_64, and completed 100-cycle and 10,000-cycle nominal runs on the QNX
VMware target. These results validate only the existing v0.4.0 scope, not the
new vehicle-motion requirements.

## Person A next actions

1. Review the SRS and the dual-motor/open-differential control boundary.
2. Close geometry, motor maps, charge acceptance, tires, steering, brake and
   control calibration decisions listed in the document.
3. Freeze coordinate frames, signs, units, parameter file and protocol-v4 C
   layouts before coding.
4. Implement the 7-DOF plant in a separate branch, with unit tests and open-loop
   manoeuvre tests before adding TC/AYC.
5. Keep Windows offline analysis and tests outside the QNX runtime control path.
