# Physical model assumptions — v0.3

## Purpose and limits

v0.3 corrects internal power accounting and makes the battery thermal model representative of a simplified full-pack equivalent. Parameters are illustrative engineering assumptions for a simulation prototype; they are not calibrated against a named production vehicle or validated for physical battery protection.

The model includes positive propulsion only. Regenerative braking, charging, cell-level electrochemistry, voltage-dependent current limits, detailed inverter switching, motor maps, road grade, battery cooling transients, and ageing are outside this increment.

## Powertrain boundary and efficiencies

The motor torque and speed are defined at the motor shaft.

- Motor shaft mechanical power: `P_motor = T_motor * omega_motor`.
- Lumped motor-plus-inverter efficiency: `eta_mi = 0.88`.
- Battery terminal electrical power: `P_batt_terminal = P_motor / eta_mi`.
- Drivetrain efficiency from motor shaft to wheels: `eta_drive = 0.95`; it is used in tractive-force calculation and is not applied again to the battery-side motor shaft power.

The 65 kW battery power ceiling is defined as **terminal electrical output power**, `V_terminal * I_battery`, not open-circuit source power. The limits process derives the torque cap using the same shared `eta_mi` constant as the plant:

`T_battery_limit = P_battery_terminal_limit * eta_mi / max(omega_motor, 25 rad/s)`

The 25 rad/s denominator floor avoids division by zero at standstill; the separate 220 Nm motor torque limit dominates at low speed.

## Battery electrical model

Open-circuit voltage is approximated as a linear function of SOC:

`OCV(SOC) = 330 V + (380 V - 330 V) * SOC`

The series resistance varies with temperature:

`R0(T) = 0.055 ohm * [1 + 0.008 / C * (T - 25 C)]`

with a 0.02 ohm lower bound.

The terminal voltage and current obey:

`V_terminal = OCV - I * R0`

`P_terminal = V_terminal * I`

Therefore, for requested positive terminal power `P`, current is obtained from the quadratic:

`R0 * I^2 - OCV * I + P = 0`

The implementation uses the physically relevant lower-current root in a numerically stable form:

`I = 2 * P / [OCV + sqrt(OCV^2 - 4 * R0 * P)]`

The solver rejects non-physical requests for which the discriminant is negative. Terminal voltage is then calculated as `OCV - I*R0`; terminal power is recorded as `V_terminal * I`.

SOC uses coulomb counting with positive current meaning discharge:

`SOC_next = SOC - I * dt / (3600 * capacity_Ah)`

The equivalent pack capacity is 180 Ah. With the linear OCV approximation, the mean OCV is 355 V and nominal stored energy is approximately 63.9 kWh (355 V * 180 Ah).

## Battery thermal model

The thermal state is a single lumped full-pack-equivalent temperature:

`C_th * dT/dt = I^2 * R0 - UA * (T - T_ambient)`

Parameters:

| Parameter | Value | Interpretation |
|---|---:|---|
| `C_th` | 350,000 J/K | Illustrative pack-level thermal capacitance (roughly 350 kg at 1 kJ/kg-K) |
| `UA` | 80 W/K | Lumped heat-rejection coefficient |
| Ambient temperature | 25 C | Fixed ambient boundary condition |

The model advances this equation using explicit Euler integration at a logical 10 ms step. The revised thermal capacity is intended to represent a pack-level equivalent, not the former 35 kJ/K small-module-like value.

## Vehicle model

| Parameter | Value |
|---|---:|
| Vehicle mass | 1,800 kg |
| Wheel radius | 0.31 m |
| Final drive ratio | 9.0 |
| Drivetrain efficiency | 0.95 |
| Rolling resistance coefficient | 0.012 |
| Drag area (`CdA`) | 0.65 m^2 |
| Air density | 1.225 kg/m^3 |

Longitudinal acceleration is calculated from tractive force less rolling and aerodynamic drag. The motor is a generic torque source; this increment does not claim a calibrated PMSM/BLDC map or a production motor speed envelope.

## Telemetry and information boundary

The plant sends the reported battery temperature, battery terminal power (`V*I`), and motor mechanical power to the controllers. The plant's true battery temperature and its internal `I^2R`/motor-inverter loss bookkeeping remain evaluator-only outputs and are not sent in controller messages.

`EVPS_PROTOCOL_VERSION` is incremented to 2 because the measurement structure has changed. All three processes must be rebuilt and deployed together.

## Interpretation

A stable nominal run should show:

- Battery terminal power at or below the active power limit (apart from small floating-point tolerance).
- `P_battery_terminal` approximately equal to `P_motor / 0.88`.
- `V_terminal * I` approximately equal to the recorded terminal power.
- Positive battery internal loss `I^2 * R0` during discharge.
- A smaller, slower pack temperature rise than v0.2 for the same drive cycle.

These checks establish model consistency, not production battery accuracy or functional safety.
