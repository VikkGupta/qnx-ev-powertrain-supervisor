# EV14 model implementation notes

## Generalized coordinates

The 14 generalized coordinates are:

`q = [X, Y, Z, phi, theta, psi, z_FL, z_FR, z_RL, z_RR, theta_FL, theta_FR, theta_RL, theta_RR]`

The integrator stores the associated rates. This results in 28 scalar state values. The six sprung-body rates are represented as body translational velocity `(u,v,w)` and body angular velocity `(p,q,r)`; the remaining eight rates are four unsprung vertical velocities and four wheel angular speeds.

## Main equations

### Body translational dynamics

For body-frame forces `(Fx,Fy,Fz)` and total horizontal vehicle mass `m`:

`m * (u_dot - r*v + q*w) = Fx`

`m * (v_dot + r*u - p*w) = Fy`

The vertical sprung-body equation uses sprung mass `m_s` and the sum of incremental suspension forces:

`m_s * (w_dot - q*v + p*u) = sum(F_susp)`

Grade and bank enter as simplified gravity components in the longitudinal/lateral force sums. Static gravity/suspension preload is treated as the nominal equilibrium and is not re-added as a perturbation force.

### Body rotational dynamics

With diagonal sprung-body inertia and body moments `(Mx,My,Mz)`:

`Ixx*p_dot + (Izz-Iyy)*q*r = Mx`

`Iyy*q_dot + (Ixx-Izz)*r*p = My`

`Izz*r_dot + (Iyy-Ixx)*p*q = Mz`

Euler angle rates use the standard 3-2-1 mapping. Pitch singularities near +/-90 degrees are rejected by the evaluator.

### Suspension and unsprung motion

For each corner, small-angle body attachment height is:

`z_corner = z + y_corner*phi - x_corner*theta`

Wheel-up/body-down compression is `s = z_wheel - z_corner`. The nominal wheel-equivalent suspension force on the sprung body is `F_s = k_w*s + c_w*s_dot`, with bump/rebound stop terms and a small Coulomb-like friction term. The unsprung vertical perturbation equation is:

`m_u*z_wheel_ddot = -F_s + delta_F_tire_z`

The tire vertical increment is `delta_F_tire_z = k_tz*(z_road-z_wheel) - c_tz*z_wheel_dot`. Normal load is bounded to `[0, 2.5 * static_corner_load]` for numerical robustness.

### Tire longitudinal/lateral forces

Wheel-centre/contact-patch velocity includes `omega_body x r_contact`. Front-wheel velocity is rotated into the steered wheel frame. The initial slips are:

`kappa = (R_eff*omega_wheel - vx_wheel) / max(abs(vx_wheel), v_regularization)`

`alpha = atan2(vy_wheel, max(abs(vx_wheel), v_regularization))`

Linear force candidates are `Fx0 = Ckappa*kappa` and `Fy0 = -Calpha*alpha + camber_thrust`. The vector is scaled when `hypot(Fx0,Fy0) > mu*Fz` so that the combined force remains within a friction circle.

### Wheel rotation and axle torque

`Jw_i*omega_dot_i = T_drive_i - T_brake_i - R_eff*Fx_i`

Front and rear motor shaft torque is limited by peak torque, regen torque, peak power and maximum motor speed. Gear ratio and gear efficiency map motor torque to axle torque. Each axle uses an open differential and equal wheel-torque split. Friction brake input is a non-negative magnitude and is applied opposite wheel rotation.

### Integration

All 28 state values are integrated with classical fourth-order Runge-Kutta. The parameter baseline specifies 1 ms integration. The implementation accepts positive steps up to 10 ms for controlled testing, but the recommended baseline remains 1 ms. The command-line demo emits a sample every 10 ms.

## Trajectory-point assessment

For each point, the kinematic steering estimate is `atan(L*kappa)`. The lateral acceleration estimate is `v^2*kappa`. A combined acceleration magnitude is compared to `utilization_limit*mu*g`. Continuity checks use the preceding point's timestamp, curvature and longitudinal acceleration.

`ACCEPT` means no configured checks were exceeded. `LIMIT` means kinematic or dynamic feasibility limits were exceeded. `REJECT` means malformed input or continuity requirements failed. This function does not modify a trajectory or produce wheel actuator commands.

## Numerical and modelling caveats

The tire vertical force is linear and the suspension geometry is fixed. Vertical load is quasi-static plus lumped incremental tire compliance; it is not an output from a full kinematic suspension solver. The tire relaxation lengths and pneumatic trail in the parameter register are retained as calibration candidates but are not active in this version. No detailed battery or motor electrical energy model is linked into EV14. The legacy v0.4 powertrain plant remains a separate executable and uses its own older pack assumptions.
