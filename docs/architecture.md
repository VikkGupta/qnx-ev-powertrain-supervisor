# Architecture — QNX EV Powertrain Supervisor v0.2

## Purpose of this increment

Implement a working three-process control path on a QNX 8.0 x86_64 virtual target. The aim is to replace the generic IPC smoke test with automotive-shaped measurement, limit, and torque-command messages.

## Processes

### 1. vehicle_plant

- Owns simulated ground-truth state: vehicle speed, battery SOC, true battery temperature, battery electrical state, motor temperature, and previous applied torque.
- Creates sensor-visible measurement snapshots.
- Requests local limits from `powertrain_limits`.
- Sends the snapshot and returned limits to `vehicle_supervisor`.
- Sends the supervisor's torque proposal back to `powertrain_limits` for independent local revalidation.
- Applies only the locally accepted torque to the next logical plant step.
- Does not transmit true battery temperature to either controller process.

### 2. powertrain_limits

- Registers `evps_powertrain_limits` using QNX name service.
- Validates message header, exact message length, and measurement ranges.
- Derates battery discharge power based on reported battery temperature and SOC.
- Applies a generic motor torque/temperature envelope.
- Returns a sequence- and timestamp-correlated torque/power limit response.
- Independently re-evaluates the envelope when the supervisor returns a proposed torque, then accepts or clamps the torque before the plant can apply it.

### 3. vehicle_supervisor

- Registers `evps_vehicle_supervisor`.
- Checks request protocol, message length, finite/range-valid measurements, sample age, and correlation of the limits reply.
- Selects NORMAL, DEGRADED, or SAFE using the initial fixed thresholds.
- Clamps the driver's positive propulsion request to the local envelope.
- Returns a deterministic torque command and fault flags.

## Communication

The plant is the client of both services. Each server uses `name_attach()` and `MsgReceive()`. The plant uses `name_open()` and synchronous `MsgSend()`. Servers return fixed-size replies via `MsgReply()`. The message path is: measurement → local envelope → supervisor proposal → local acceptance/clamp → plant application.

The sample timestamp is captured by the plant using `CLOCK_MONOTONIC`. The limits service preserves the sample timestamp and sequence in its response. The supervisor verifies that the returned limits correspond to the same sample.

## Logical simulation model

- Logical time step: 10 ms.
- Vehicle longitudinal model: tractive force minus rolling and aerodynamic road load.
- Battery: OCV approximation, temperature-dependent series resistance, coulomb-counted SOC, and lumped thermal balance.
- Motor: generic torque request with local torque/temperature and power envelope; no electromagnetic model.
- Inverter/drivetrain losses are represented by a lumped efficiency factor.

The plant advances logical time but does not yet pace itself to wall-clock 100 Hz. Wall-clock timing and periodic scheduling will be a separate later increment.

## Current operating modes

- NORMAL: valid, fresh measurements; no threshold fault.
- DEGRADED: battery temperature, motor temperature, or SOC reaches configured warning thresholds; apply additional torque derating.
- SAFE: invalid/stale critical data, invalid limits, critical voltage/SOC/temperature threshold; propulsion torque set to zero.

These are simulation behaviours only. They are not validated physical EV safety responses.

## Not yet implemented

- Independent battery thermal observer.
- Temperature sensor bias injection and residual/persistence logic.
- Cross-domain energy-balance residual and fault attribution.
- Regenerative braking.
- CAN/real hardware interfaces.
- QNX thread-priority and periodic-timer configuration.
- Watchdog/HAM recovery.
- Python experiment harness and charts.
- AI advisory estimator.
