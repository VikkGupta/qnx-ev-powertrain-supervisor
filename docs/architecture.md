# System architecture — QNX EV Powertrain Integrity Supervisor v0.4

## System purpose

The prototype studies cross-domain physical consistency monitoring in a simulated EV powertrain. QNX runs three independent application processes. The vehicle supervisor owns an independent thermal observer and residual bank; it evaluates whether measurements from the battery, electrical, motor and vehicle domains agree with simplified physical relationships.

v0.4 is a diagnostic foundation. Residuals are reported but do not yet change the torque command. Fault isolation, uncertainty-aware envelope synthesis, and AI-assisted diagnosis are future increments and are not represented as implemented in this release.

## QNX process architecture

### Process 1 — `vehicle_plant`

Responsibilities:

- Own simulated battery, motor and longitudinal vehicle state.
- Generate sensor-visible measurements with sequence and monotonic timestamp.
- Keep true battery temperature and internal loss accounting on the evaluator side.
- Request a local powertrain operating envelope.
- Request a supervisory torque decision.
- Submit the proposed torque for independent local acceptance.
- Apply only locally accepted torque and advance the plant.
- Emit CSV-like telemetry including evaluator-only truth and supervisor diagnostic residuals.

### Process 2 — `powertrain_limits`

Responsibilities:

- Calculate the local battery-terminal-power envelope.
- Apply existing SOC, battery-temperature and motor-temperature derating rules.
- Convert power limits into an available motor torque envelope.
- Independently recompute the local limit before accepting a supervisor proposal.
- Clamp any proposal that exceeds its local envelope.

### Process 3 — `vehicle_supervisor`

Responsibilities:

- Validate measurement, message version, size, sequence/timestamp association and limit reply.
- Preserve the existing NORMAL / DEGRADED / SAFE operating-mode framework and deterministic torque arbitration.
- Own an independent approximate battery thermal state observer.
- Calculate thermal, voltage-model, terminal-power, power-conversion and SOC/current residuals.
- Track immediate threshold exceedances and three-sample persistence.
- Return the residual report to the plant for logging.

The integrity report is diagnostic-only in v0.4. Existing range/freshness checks continue to influence the operating mode; residual flags do not yet change mode or torque.

## Message flow

For each plant sample:

1. Plant sends `EVPS_MSG_LIMITS_REQUEST` to `powertrain_limits`.
2. Limits process replies with `EVPS_MSG_LIMITS_REPLY`.
3. Plant sends the measurement and limits reply to `vehicle_supervisor` using `EVPS_MSG_SUPERVISOR_REQ`.
4. Supervisor calculates its deterministic torque proposal and integrity residual report, then returns `EVPS_MSG_SUPERVISOR_REP`.
5. Plant submits the proposed torque to `powertrain_limits` using `EVPS_MSG_TORQUE_ACCEPT_REQUEST`.
6. Limits process independently re-evaluates its local envelope and returns `EVPS_MSG_TORQUE_ACCEPT_REPLY`.
7. Plant applies only the locally accepted torque.

The QNX processes use native synchronous message passing (`name_attach`, `name_open`, `MsgSend`, `MsgReceive`, `MsgReply`). No fourth QNX process is introduced in v0.4.

## Information boundary

The measurement message contains controller-visible signals: SOC, battery terminal voltage/current/power, reported temperature, motor speed/mechanical power/temperature, vehicle speed and driver requests.

The following plant values remain evaluator-only and are not sent over IPC:

- true battery temperature;
- internal battery `I^2R` loss bookkeeping;
- motor/inverter loss bookkeeping.

This separation is necessary to evaluate an independent observer without allowing it to read the answer from the plant.

## Cross-domain monitor

The integrity module is compiled into and executed inside `vehicle_supervisor`:

- thermal observer: current-driven lumped thermal state with deliberately mismatched parameters;
- voltage model residual: measured terminal voltage vs OCV/SOC and observer resistance prediction;
- terminal-power consistency: reported terminal power vs measured `V*I`;
- electromechanical conversion residual: measured mechanical power vs configured efficiency times terminal power;
- SOC/current residual: measured SOC change vs coulomb-counted change;
- sample sequence check: exposes gaps and out-of-order samples.

See `integrity_engine.md` for equations, thresholds, persistence and limitations.

## Host environment

The Windows host provides:

- QNX `qcc` cross-compilation through QNX Local Terminal;
- MSVC-based portable unit tests through Developer Command Prompt;
- SSH/SCP deployment to the VMware QNX 8.0 x86_64 target;
- Python telemetry parsing and plotting.

Host-side tools are development and evaluation utilities. They are not in the QNX control path.

## Timing interpretation

The plant uses a 10 ms logical time increment. It currently executes as fast as synchronous IPC allows. This is not a wall-clock periodic 100 Hz task. VMware timing is not evidence of physical ECU hard-real-time performance.
