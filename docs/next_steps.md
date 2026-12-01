# Next development steps after v0.4.2

1. Run `build_host_tests.cmd` under MSVC on Windows and archive the complete output.
2. Run `build.cmd` using QNX SDP 8.0; fix any target-toolchain-specific issues.
3. Deploy `vehicle_dynamics_14dof` to the VMware QNX 8.0 target and compare a deterministic run against the host build.
4. Add road-bump, steering step/sine, braking-in-turn, split-mu, grade and bank scenario logs.
5. Perform timestep convergence at 1.0, 0.5 and 0.25 ms and quantify changes in speed, yaw, roll, pitch and wheel loads.
6. Calibrate tire and suspension parameters with a documented source and parameter-identification method; do not imply the current generic values are measured vehicle data.
7. Upgrade the tire model (transient relaxation, Fiala/brush, then Magic Formula where data supports it) and add suspension kinematic/camber/toe maps.
8. Define the EV14 sensor/actuator interface and decide the process boundary before connecting it to the QNX supervisor. Keep evaluator-only plant truth out of the controller-visible message contract.
9. Integrate battery/motor electrical dynamics only after consolidating the 800-V pack and dual-motor parameter source; do not reuse legacy v0.4 powertrain constants.
10. Implement a trajectory/actuator allocation loop and closed-loop experiments only after the standalone plant response has been inspected.
11. Add QNX scheduling, latency, CPU-load and process-failure evidence. VMware results are not hard-real-time evidence.
12. Consider functional-safety analysis only after software architecture, safety goals, item definition and failure behaviour are explicitly scoped. No ASIL claim is appropriate at this stage.
