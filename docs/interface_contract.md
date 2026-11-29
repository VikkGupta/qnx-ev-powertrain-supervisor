# Interface contract — v0.2

## Conventions

- Distance: metres (m)
- Time: seconds (s)
- Speed: metres per second (m/s)
- Angular speed: radians per second (rad/s)
- Torque: newton-metres (Nm)
- Power: watts (W)
- Voltage: volts (V)
- Current: amperes (A); positive means battery discharge
- Temperature: degrees Celsius (°C)
- SOC: fraction from 0.0 to 1.0
- Propulsion torque: positive only in v0.2; regenerative/negative torque is reserved but not implemented
- `timestamp_ns`: sample timestamp captured from `CLOCK_MONOTONIC` on the QNX target

## Common header

Each request/reply starts with `evps_message_header_t`:

| Field | Meaning |
|---|---|
| `type` | Application message type; allocated above QNX's reserved `_IO_MAX` range |
| `version` | Protocol version, currently 1 |
| `sequence` | Monotonically increasing sample sequence for one plant run |
| `timestamp_ns` | Monotonic timestamp of the sample being processed |
| `message_size` | Exact expected C structure size in bytes |
| `source_id` | Logical sender identifier |

Receivers check the QNX `_msg_info.msglen` and `_msg_info.srcmsglen`, as well as the application header's `message_size`.

## Message sequence

1. `vehicle_plant` → `powertrain_limits`: `evps_limits_request_t` containing one `evps_measurement_t`.
2. `powertrain_limits` → `vehicle_plant`: `evps_limits_reply_t` containing a discharge-power limit and maximum drive torque.
3. `vehicle_plant` → `vehicle_supervisor`: `evps_supervisor_request_t` containing the measurement and the correlated local limits reply.
4. `vehicle_supervisor` → `vehicle_plant`: `evps_supervisor_reply_t` containing requested torque, permitted torque, mode and fault flags.
5. `vehicle_plant` → `powertrain_limits`: `evps_torque_accept_request_t` containing the same measurement and supervisor torque proposal.
6. `powertrain_limits` → `vehicle_plant`: `evps_torque_accept_reply_t` containing the independently accepted/clamped torque and the local maximum.
7. The plant applies only `locally_accepted_torque_nm` to the next logical plant step.

## Process ownership

- `vehicle_plant` owns hidden physical state and sensor generation. It does not send true battery temperature to either controller.
- `powertrain_limits` owns local battery/motor operating-envelope calculations and the final local torque acceptance check.
- `vehicle_supervisor` owns vehicle-level mode selection, freshness/correlation checks and the supervisor torque proposal.

## Invalid measurements

For a correctly structured request whose sensor values fail range/finite checks, `powertrain_limits` responds with zero available power/torque and `EVPS_LIMIT_INVALID_MEASUREMENT`. The supervisor converts this condition into SAFE and returns zero propulsion torque. Malformed protocol messages (wrong type/version/length/source) receive a QNX message error instead.
