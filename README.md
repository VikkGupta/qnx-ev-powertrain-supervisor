# QNX EV Powertrain Supervisor — v0.2 vertical slice

This increment moves from the two-process IPC smoke test to the first three-process application skeleton:

1. `vehicle_plant` — owns simplified simulated vehicle/battery state and orchestrates each logical cycle.
2. `powertrain_limits` — receives a measurement snapshot, calculates a battery/motor torque envelope, and independently revalidates the supervisor's proposed torque before returning an accepted value.
3. `vehicle_supervisor` — validates message freshness and consistency, selects NORMAL/DEGRADED/SAFE, and returns a permitted propulsion torque proposal.

All three are native QNX C processes. Python is not part of the real-time control path; it will be used later on the Windows host for log analysis, charts, test automation, and optional ML training.

## Important scope note

This is an educational simulation prototype, not a production BMS, motor controller, vehicle ECU, or safety-certified system. Regenerative braking, real sensor drivers, CAN, an independent thermal observer, cross-domain residual diagnosis, hard real-time scheduling, fault injection, and AI are not implemented in v0.2.

The plant contains a hidden simulated battery temperature. Only the reported sensor value is transmitted to the controller processes. In this increment the sensor bias is zero; the independent observer and controlled bias experiment will be added next.

The plant advances in 10 ms **logical** steps but currently runs as fast as synchronous IPC permits. This is not yet a wall-clock 100 Hz real-time loop. Do not interpret VMware timing as a hard real-time guarantee.

## Build on Windows

1. Open VS Code.
2. In QNX Toolkit, select the installed SDP.
3. Select **QNX Commands → Open QNX Local Terminal**.
4. Change directory to this project folder.
5. Run:

```cmd
build.cmd
```

The script uses `qcc -Vgcc_ntox86_64` and produces:

- `build\vehicle_plant`
- `build\powertrain_limits`
- `build\vehicle_supervisor`

## Deploy to the running QNX VMware target

The example below assumes the target currently has IP `YOUR_QNX_TARGET_IP`, user `qnxuser`, and the SSH MAC workaround that was successful in this environment.

Set the target IP address to the address reported by
`ifconfig -a` inside your QNX virtual machine.

Example:

$QNX_TARGET_IP = "YOUR_QNX_TARGET_IP"

From Windows PowerShell, in the project directory:

```powershell
scp -o MACs=hmac-sha2-256 build\vehicle_plant build\powertrain_limits build\vehicle_supervisor qnxuser@${QNX_TARGET_IP}:/data/home/qnxuser/
```

If the installed OpenSSH SCP client requires legacy SCP mode, use `-O`:

```powershell
scp -O -o MACs=hmac-sha2-256 build\vehicle_plant build\powertrain_limits build\vehicle_supervisor qnxuser@${QNX_TARGET_IP}:/data/home/qnxuser/
```

## Run on QNX

Open three separate SSH sessions to the QNX target. Use the same SSH command that worked during setup:

```powershell
ssh -m hmac-sha2-256 qnxuser@${QNX_TARGET_IP}
```

In each QNX session:

```sh
cd /data/home/qnxuser
chmod +x vehicle_plant powertrain_limits vehicle_supervisor
```

Start the servers first.

**Terminal 1 — powertrain limits:**

```sh
./powertrain_limits
```

Expected:

```text
[limits] Ready. Service: /dev/name/local/evps_powertrain_limits
```

**Terminal 2 — supervisor:**

```sh
./vehicle_supervisor
```

Expected:

```text
[supervisor] Ready. Service: /dev/name/local/evps_vehicle_supervisor
```

**Terminal 3 — vehicle plant/client:**

```sh
./vehicle_plant 100
```

The plant runs 100 logical cycles by default. You can request another count from 1 to 10000:

```sh
./vehicle_plant 500
```

The plant prints a compact CSV-like telemetry view every 10 cycles. The limits and supervisor processes remain running so another plant run can connect. Stop server sessions with Ctrl+C when finished.

## Protocol and IPC

The common message contract lives in `common/evps_messages.h`. Every message includes a type, protocol version, sequence number, `CLOCK_MONOTONIC` sample timestamp, message size, and source ID.

The servers use `name_attach()` and `MsgReceive()`; the plant uses `name_open()` and `MsgSend()`; servers return fixed-size responses with `MsgReply()`. Receivers validate both the received and source message lengths using the `_msg_info` filled by `MsgReceive()`.

## v0.2 acceptance checks

- All three binaries compile without errors using the QNX x86_64 compiler target.
- Both server services register successfully.
- The plant connects to both services.
- 100 measurement/limits/supervisor cycles complete.
- Every response has a matching sequence and timestamp.
- The supervisor's permitted propulsion torque is finite and non-negative.
- The powertrain-limits process independently accepts or clamps the proposed torque against its local envelope.
- The plant applies only the locally accepted torque.
- Normal run remains in NORMAL mode for the nominal starting conditions.

These checks are intended for the first integration run. We will add unit tests, fault scenarios, and measured timing evidence in later increments.
