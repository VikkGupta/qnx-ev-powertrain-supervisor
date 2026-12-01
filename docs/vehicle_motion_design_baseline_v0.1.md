> **Status: superseded by v0.4.2.** This 7-DOF design baseline is retained as historical design context. The current implemented vehicle-motion baseline is the 14-DOF architecture in `vehicle_motion_architecture_v0.2.md` and `vehicle_motion_srs_v0.2.docx`.

# Vehicle-motion design baseline v0.1

This note summarizes the full requirements/interface document in
[`vehicle_motion_srs_v0.1.docx`](vehicle_motion_srs_v0.1.docx). The DOCX is the
controlling detailed design artifact; this Markdown file is a navigation summary.

## Status

- Package: **v0.4.1**
- Design: **vehicle-motion requirements/interface baseline v0.1**
- Runtime source: **v0.4.0 behavior**
- Existing QNX IPC: **protocol v3**
- Protocol v4: **proposed only; not implemented**

v0.4.1 is a documentation/architecture increment. It does not claim that the
7-DOF plant or new motion-control features are present in the C executables.

## Selected vehicle architecture

### Mechanical model: 7-DOF planar model

The seven mechanical states are:

1. Longitudinal body velocity `u` (m/s)
2. Lateral body velocity `v` (m/s)
3. Yaw rate `r` (rad/s)
4. Front-left wheel speed `omega_FL` (rad/s)
5. Front-right wheel speed `omega_FR` (rad/s)
6. Rear-left wheel speed `omega_RL` (rad/s)
7. Rear-right wheel speed `omega_RR` (rad/s)

The plant shall calculate wheel-centre velocities, transform them into each
wheel frame, calculate slip ratio and slip angle, evaluate combined tire forces,
and integrate body and wheel rotational dynamics. The initial proposed tire
law is a transparent linear stiffness model followed by friction-ellipse
saturation. A higher-fidelity tire model is a later option, not a prerequisite.

### Drivetrain: dual-motor front/rear AWD

- One traction motor drives the front axle through a fixed reduction and open differential.
- One traction motor drives the rear axle through a fixed reduction and open differential.
- Each motor has its own torque/speed capability and feedback.
- Both motors share the battery's aggregate discharge and charge acceptance limits.
- Four friction-brake actuators are represented individually.

**Capability boundary:** with an open differential on each axle, the two motors
provide front/rear axle torque distribution, not independently commanded
left/right electric wheel torque. Initial yaw-moment intervention is brake-based.
True left/right electric torque vectoring requires a different hardware
abstraction, such as active differentials or four independent motors.

## Driver and actuator interfaces

Initial driver command:

- Accelerator pedal position (fraction 0..1)
- Brake pedal position (fraction 0..1)
- Steering-wheel angle (rad)

Steering-wheel torque and EPS/steering-column dynamics are deferred. The plant
shall convert steering-wheel angle to road-wheel angle using a configurable
steering ratio and Ackermann geometry, then apply configurable steering actuator
lag, rate and angle limits.

## Motion-control responsibilities

- **TC:** detects excessive driven-wheel slip and requests bounded axle torque reduction; initial architecture may use axle-level torque reduction plus individual brake intervention where specified.
- **Yaw reference:** calculates a speed- and steering-dependent desired yaw rate, bounded by estimated available tire grip.
- **AYC:** calculates a corrective yaw moment from yaw-rate error and achieves it initially through differential friction braking.
- **Front/rear torque distribution:** allocates propulsion/regen demand between the front and rear motors within their individual constraints and the shared battery envelope.
- **Regenerative braking:** models negative motor torque and charge-power/current acceptance; friction braking fills the remaining driver braking request.
- **Common allocation:** resolves simultaneous longitudinal-force, yaw-moment, traction and powertrain requests deterministically. TC/AYC/regen shall not independently overwrite one another's actuator commands.

## QNX process mapping

The initial process plan retains the three existing QNX applications:

1. `vehicle_plant`: owns simulated physical truth, 7-DOF dynamics, steering, tires, wheel states, dual motors and brake actuators.
2. `vehicle_supervisor`: receives sensor-visible feedback and driver commands; coordinates TC, yaw reference/AYC, axle-torque distribution, brake blending, allocation and integrity diagnostics.
3. `powertrain_limits`: independently revalidates front/rear motor commands against each motor's speed/torque envelope and aggregate battery discharge/charge constraints.

Algorithm modules should be separated into testable C translation units. They do not automatically require a separate QNX process each. Process boundaries should be selected based on execution scheduling, failure containment, data ownership and IPC cost.

## Interface design rules

The future protocol-v4 contract shall define:

- Explicit fixed-width fields, units, sign conventions, structure sizes, protocol version, sample sequence and monotonic timestamp.
- Driver command and steering data.
- Four wheel speeds and four wheel-level measurements/feedback channels.
- Yaw rate and lateral acceleration from the IMU abstraction.
- Front/rear motor speed, torque feedback, temperatures and individual limits.
- Per-wheel friction-brake request/feedback.
- Shared battery discharge and charge power/current acceptance.
- Four wheel actuator requests plus separate front/rear motor torque requests.
- Validity flags, stale-data handling, reset semantics and deterministic fallback behavior.

The exact C layouts and data dictionary are in the detailed DOCX. Do not implement from this summary alone.

## Critical compatibility rule

The current v0.4.0 executable source uses **protocol version 3**. The future protocol-v4
proposal changes message shapes and semantics. All three applications must be
migrated and deployed together; mixed v3/v4 payloads must be rejected.

## Open decisions before implementation

- Confirm vehicle geometry: wheelbase, CG-to-axle distances, track widths, CG height and yaw inertia.
- Confirm front/rear motor torque-speed limits and the intended aggregate torque envelope.
- Define battery maximum charge current/power and separate regen efficiency.
- Select per-corner tire stiffness, friction scenarios, wheel inertia and load-transfer parameters.
- Define steering actuator angle/rate/time constant and low-speed slip regularization.
- Define per-wheel brake torque/rate limits and feedback semantics.
- Freeze sign conventions, parameter file, message layouts, and controller/allocator ownership.

Illustrative values in the requirements document are placeholders for simulation
bring-up, not production vehicle calibration.

## Implementation gates

1. Review and close the open-decision register; freeze units, signs and protocol-v4 interfaces.
2. Implement and unit-test the 7-DOF plant and tire/steering models.
3. Add front/rear motor models and signed motoring/regen power balance.
4. Add TC, yaw reference, brake-based AYC and deterministic allocation.
5. Add regen/friction blending and actuator feedback.
6. Expand integrity monitoring to wheel speed, steering, IMU, motor and brake channels.
7. Profile QNX wall-clock execution, IPC latency and jitter separately from logical simulation time.

## Non-goals and claims

This remains an educational simulation/research prototype. It is not a production
vehicle controller, brake-by-wire safety concept, ASIL-certified ECU or evidence
of hard-real-time performance. The 7-DOF designation refers to the seven
mechanical states listed above; it does not include sprung-mass heave, roll or
pitch dynamics.
