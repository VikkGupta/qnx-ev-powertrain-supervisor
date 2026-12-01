# System architecture — QNX Integrated Vehicle Dynamics & Motion Supervisor

## Architecture baseline v0.4.2

The repository now has two deliberately separate execution paths.

## 1. Legacy EVPS v0.4 QNX services

Three QNX 8.0 x86_64 processes continue to provide the original longitudinal/powertrain demonstrator:

- `vehicle_plant`: owns the legacy battery, motor and longitudinal vehicle plant; generates measurements and applies locally accepted torque.
- `powertrain_limits`: calculates and revalidates the legacy pack/motor torque envelope.
- `vehicle_supervisor`: performs existing message/range checks, operating-mode arbitration and the independent battery thermal observer/residual bank.

The three services use QNX native message passing and `EVPS_PROTOCOL_VERSION == 3`. Their older battery assumption set remains in `common/evps_model.h`.

## 2. New EV14 standalone vehicle-dynamics subsystem

The new subsystem is portable C11. It does not include QNX-specific message headers:

- `common/ev14_model.h`: parameter, state, input, output and trajectory assessment types.
- `src/ev14_model.c`: parameter validation, 14-DOF dynamics, RK4 integration and trajectory feasibility checks.
- `src/vehicle_dynamics_14dof.c`: scenario runner and CSV-like output.

The `build.cmd` script builds it as `build/vehicle_dynamics_14dof`. It can run independently from the legacy QNX services.

## 3. 14-DOF plant structure

```text
Driver / scenario inputs
  steering road-wheel angle
  front and rear motor shaft torque
  four friction brake torque magnitudes
  four road heights and friction values
                 |
                 v
       +----------------------+
       |      EV14 Plant      |
       |                      |
       | Sprung rigid body    |
       | X/Y/Z + roll/pitch/yaw|
       |                      |
       | 4 unsprung z states  |
       | 4 wheel-spin states  |
       |                      |
       | Suspension + ARBs   |
       | Tire combined slip  |
       | Dual-motor AWD      |
       | Road loads           |
       +----------+-----------+
                  |
                  v
       State + force measurements
                  |
                  v
       +----------------------+
       | Trajectory Feasibility|
       | Kinematic / dynamic  |
       | continuity checks    |
       +----------+-----------+
                  |
           ACCEPT / LIMIT / REJECT
```

The 14 generalized coordinates are six sprung-body coordinates (global position X/Y/Z and roll/pitch/yaw), four unsprung vertical coordinates and four wheel rotation coordinates. The integrated state contains the 14 coordinates and their 14 rates, for 28 first-order scalar state values.

## 4. Trajectory feasibility functions

`ev14_motion_assess` evaluates one trajectory point against:

- road-wheel steering feasibility from `atan(wheelbase * curvature)`;
- combined longitudinal/lateral acceleration versus a configurable fraction of `mu*g`;
- longitudinal drive and braking acceleration bounds;
- sample timestamp, curvature-rate and longitudinal-jerk continuity.

It returns `ACCEPT`, `LIMIT` or `REJECT` and a diagnostic flag mask. It does not generate a corrected trajectory, perform closed-loop tracking or allocate a new actuator command.

## 5. Integration boundary and migration plan

The EV14 subsystem is not yet wired into the old `vehicle_supervisor`/`powertrain_limits` message flow. There is no EV14 QNX IPC protocol in v0.4.2. Protocol v3 remains unchanged for the original services.

Next integration increment should define a versioned sensor/actuator snapshot contract containing the 14-DOF state estimate, wheel-level loads/slips, road friction estimate, trajectory point and actuator status. A future vehicle supervisor can consume the sensor-facing interface and must not receive hidden plant truth or injected evaluator fault labels.

The new nominal parameter set under `parameters/` uses 700 V nominal / 84 kWh battery assumptions. The legacy powertrain plant retains its 330–380 V / 180 Ah / 65 kW illustrative battery assumptions. These are separate configurations and must not be mixed.

## 6. Limitations

The first EV14 implementation uses fixed suspension hard points, linear wheel-equivalent springs/dampers, simple bump/rebound stops, linear slip stiffness, a friction circle, simplified road grade/bank forces, diagonal sprung-body inertias and no active suspension. It does not yet include tire relaxation, full Fiala/Magic Formula behavior, dynamic suspension kinematics, steering/brake actuator dynamics, high-fidelity battery/e-motor dynamics or trajectory tracking.

It is an engineering simulation prototype, not a production ECU or safety-certified implementation. QNX target build, QNX runtime comparison, model correlation and timing measurements remain external test activities.
