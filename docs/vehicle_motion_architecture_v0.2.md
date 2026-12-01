# Vehicle Motion & Powertrain Supervisor — Architecture v0.2

**Release:** v0.4.2 implementation increment
**Model:** 14-DOF full-car rigid-body / four-corner suspension baseline
**Vehicle:** generic 2,000 kg mid-size AWD electric fastback sedan
**Status:** standalone plant and trajectory feasibility functions implemented; integration with the existing protocol-v3 QNX supervisory loop is not yet complete.

## 1. Architecture decision

The earlier 7-DOF planar design is superseded by a 14-DOF mechanical model. The implementation uses one sprung rigid body, four independent unsprung vertical masses and four wheel rotational inertias:

| Coordinates | DOF | Meaning |
|---|---:|---|
| `X, Y, Z` | 3 | Sprung-body position in the inertial frame |
| `roll, pitch, yaw` | 3 | Sprung-body orientation (3-2-1 Euler representation) |
| `z_FL, z_FR, z_RL, z_RR` | 4 | Four unsprung vertical positions |
| `theta_FL, theta_FR, theta_RL, theta_RR` | 4 | Four wheel rotation coordinates |
| **Total** | **14** | **28 first-order state values (`q` and `q_dot`)** |

Body translational velocities `(u,v,w)` and angular rates `(p,q,r)` are body-frame rates corresponding to the six sprung-body coordinates. Each wheel has vertical velocity and spin rate.

## 2. Software architecture

```text
                 Windows development host
          MSVC / GCC tests | Python analysis | Git
                           |
                   QNX 8.0 x86_64
                           |
      +--------------------+----------------------+
      |                                           |
      v                                           v
Legacy v0.4 QNX services                  New EV14 standalone model
+------------------------+                +--------------------------+
| vehicle_plant          |                | vehicle_dynamics_14dof   |
| powertrain_limits      |                | ev14_model               |
| vehicle_supervisor     |                | trajectory feasibility   |
| protocol v3            |                | CSV-style simulation log |
+------------------------+                +--------------------------+
      |                                           |
      +-- Existing longitudinal powertrain       +-- 14-DOF chassis plant
          prototype, 330-380 V battery               nominal 700 V / 84 kWh
          model unchanged                             vehicle parameters
```

The EV14 module is portable C11 and does not depend on QNX-specific message headers. The QNX executable is a standalone simulation target. It is not yet connected to `vehicle_supervisor`, `powertrain_limits`, or the protocol-v3 IPC messages. No protocol-v4 migration is claimed in this release.

## 3. Module responsibilities

- `ev14_params_default`: loads the nominal sedan assumptions compiled into the model.
- `ev14_params_validate`: validates positive rates, inertias, mass closure, static load closure and actuator ranges.
- `ev14_state_zero`: creates a flat-road initial condition and matches wheel spin to the initial vehicle speed.
- `ev14_evaluate`: evaluates tire, suspension, powertrain, aerodynamic, body and wheel accelerations.
- `ev14_step_rk4`: advances all 14 mechanical coordinates using classical fixed-step RK4.
- `ev14_motion_assess`: performs a trajectory-point feasibility gate for steering curvature, combined acceleration/friction and sample continuity.
- `vehicle_dynamics_14dof`: runnable command-line scenario driver and CSV-like logger.

## 4. Mechanics and signs

The body origin is the sprung-mass CG. Body axes are `x` forward, `y` left, `z` up. Front axle wheel centres are at positive body `x`; rear axle wheel centres at negative `x`. FL/RL are positive `y`. Positive roll raises the left side; positive pitch lowers the front axle; positive yaw turns the vehicle left.

Small-angle suspension attachment vertical displacement is approximated by:

`z_corner = z_body + y_corner * roll - x_corner * pitch`

For each corner, suspension force uses wheel-equivalent linear spring and damper rates, with bump and rebound stop stiffness beyond configured travel. Anti-roll stiffness is an additional restoring body roll moment.

Tire normal load is static corner load plus the incremental tire vertical spring/damper force. Tire longitudinal and lateral forces use linear slip stiffnesses, followed by a friction-circle saturation at `mu * Fz`. Front steering angle rotates FL/FR tire forces into body axes. The two axle motors distribute torque equally across the two wheels on that axle through the assumed open differential.

## 5. Motion supervisor gate

`ev14_motion_assess` evaluates one trajectory point:

- **Kinematic:** `delta_required = atan(wheelbase * curvature)` against the road-wheel steering limit.
- **Dynamic:** `a_y = v^2 * curvature`; `sqrt(a_x^2 + a_y^2)` against a configurable fraction of `mu * g`, plus longitudinal acceleration/deceleration limits.
- **Continuity:** timestamp ordering and maximum sample gap, curvature-rate and longitudinal-jerk bounds relative to the preceding point.

Verdicts are `ACCEPT`, `LIMIT`, or `REJECT`. `LIMIT` is a feasibility warning/verdict only; this version does not synthesize a modified trajectory or actuator command.

## 6. Preserved boundaries

- The original v0.4.0 battery/longitudinal plant and its integrity observer remain intact and use their original illustrative 330–380 V / 180 Ah / 65 kW model.
- The EV14 nominal parameter set is separate: 700 V nominal, 84 kWh, dual-motor AWD, and a 2,000 kg total vehicle mass.
- The current `EVPS_PROTOCOL_VERSION` remains 3. The EV14 module has no new IPC contract in v0.4.2.
- The EV14 plant's true states are model outputs; the trajectory feasibility function receives only explicit trajectory-point values. A future sensor/observer layer must establish the controller-visible boundary before closed-loop supervisory integration.

## 7. Known model limitations

This version uses a single rigid sprung body, fixed suspension hard points, linear spring/damper rates, simplified bump/rebound stops, linear tire slip stiffness and a friction circle. It does not model suspension kinematic maps, anti-dive/anti-squat, compliance steer, dynamic camber/toe, tire relaxation states, transient tire aligning moment, detailed tire carcass/contact patch, active suspension, brake hydraulics, steering actuator dynamics, motor electrical dynamics, battery electrochemistry, road-profile generation, bank/grade frame transformation, or load-dependent Magic Formula tire coefficients.

The horizontal translation uses total vehicle mass. Vertical heave uses sprung mass. Roll/pitch/yaw inertias are the sprung-body nominal values in the register; unsprung rotational inertia contributions are not separately added to the rigid-body inertia tensor. These modelling choices are declared approximations for the first simulation baseline.

## 8. Execution and verification status

Host regression suite includes the legacy v0.4 physical-model tests, v0.4 integrity tests and EV14 model tests. EV14 tests exercise static equilibrium, mass/load closure, propulsion, braking, steering/yaw/roll, pitch, road-bump/heave coupling, friction saturation, input validation, trajectory acceptance/limiting/rejection and a 5,000-step run. The QNX build script includes the standalone executable, but target compilation and QNX runtime validation must be performed on the user's QNX SDP/VMware environment.

This is not a production vehicle controller, ISO 26262 work product, ASIL-rated design, or proof of hard-real-time performance.
