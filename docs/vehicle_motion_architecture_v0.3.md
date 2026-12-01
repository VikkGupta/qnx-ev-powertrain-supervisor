# Vehicle Motion Architecture v0.3 — Integrated v0.4.3 Runtime

## Purpose

This architecture supersedes the v0.4.2 standalone-plant boundary for the EV14 demonstration. It integrates the 14-DOF plant, EV14-specific battery/powertrain, motion feasibility and battery integrity observer in a single controller process.

## Runtime components

| Component | Implementation | Responsibility | Rate |
|---|---|---|---:|
| Scenario input | CLI defaults / API input struct | Driver request and road conditions | Scenario-defined |
| Motion feasibility | `ev14_model.c` assessment functions | Curvature, speed, acceleration and continuity checks | 100 Hz |
| EV14 powertrain | `ev14_powertrain.c` | Battery and two motor envelopes, regen and friction blend | 100 Hz |
| Actuator shaping | `vehicle_motion_system.c` | Steering lag/rate and brake lag/slew | 100 Hz command update |
| Vehicle plant | `ev14_model.c` | 14-DOF rigid body, suspension and wheel dynamics | 1 kHz |
| Battery observer | `ev14_supervisor.c` | Thermal, voltage, power and SOC residuals | 100 Hz |
| Mode arbitration | `ev14_supervisor.c` | NORMAL / DEGRADED / SAFE | 100 Hz |
| Telemetry | `vehicle_motion_system.c` | Schema-1 CSV output | 100 Hz |
| Dashboard | HTML + local Plotly | File import, plots, tables and export | Offline/user-driven |

## Process view

```text
QNX process: vehicle_motion_system
+-------------------------------------------------------------+
| Input scenario                                               |
|    |                                                        |
| Motion feasibility -> EV14 powertrain -> actuator shaping   |
|                                         |                    |
|                                         v                    |
|                                  14-DOF vehicle plant         |
|                                         |                    |
|                                  EV14 battery observer       |
|                                         |                    |
|                                  mode + CSV telemetry        |
+-------------------------------------------------------------+
                    |
                    v
          vehicle_motion_v043.csv
                    |
             SCP / Windows host
                    |
                    v
          Offline engineering dashboard
```

## Relationship to legacy v0.4

The legacy `vehicle_plant`, `powertrain_limits` and `vehicle_supervisor` executables remain compiled for regression continuity. They continue to use their existing v0.4 data contract and low-voltage battery assumptions. The v0.4.3 integrated EV14 process has its own matching powertrain and observer modules; no protocol-v3 IPC link is claimed between the two systems.

## Data contract

The integrated CSV schema is version 1 and has 66 columns. Column names and semantic definitions are represented by `vehicle_motion_telemetry_write_header()` and `vehicle_motion_telemetry_write_row()`. The validator checks required fields, finite numeric values, strictly increasing time and sequence, SOC envelope and 800-V-class pack voltage range.

## Architectural boundary

This is a single-process integration demonstrator. A later distributed HPC/RTU split could move the motion planning/visualisation workloads and safety-oriented supervisor into different compute domains, but that decomposition is not implemented here.
