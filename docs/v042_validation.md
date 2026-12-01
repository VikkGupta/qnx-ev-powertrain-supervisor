# v0.4.2 validation and test plan

**Release:** QNX Integrated Vehicle Dynamics & Motion Supervisor v0.4.2
**Verification environment:** Linux x86_64 / GCC in the current authoring container
**Date:** 2026-12-01

## 1. Test layers

### Existing v0.4 regression

- `test_evps_model`: prior physical-model and Thevenin battery solver unit tests.
- `test_evps_integrity`: prior observer and cross-domain residual tests.

These regression targets are retained without reclassifying their earlier evidence.

### New EV14 regression

`tests/test_ev14_model.c` exercises:

1. Nominal parameter validation.
2. Total mass closure (1,812 kg sprung + 188 kg unsprung = 2,000 kg).
3. Wheelbase closure (2.95 m).
4. Static normal-load closure against vehicle weight.
5. Rejection of invalid parameter mass closure.
6. Flat-road, zero-input equilibrium.
7. Non-negative tire normal loads.
8. Dual-motor acceleration.
9. Four-wheel friction braking.
10. Steering-to-yaw response.
11. Lateral acceleration response.
12. Body roll response.
13. Longitudinal acceleration-to-pitch coupling.
14. Single-wheel bump-to-unsprung response.
15. Road-bump coupling into body heave/pitch.
16. Friction-circle saturation.
17. Oversized integration-step rejection.
18. NaN input rejection.
19. Nominal straight trajectory acceptance.
20. Low-friction/high-curvature trajectory limiting.
21. Trajectory sample-gap rejection.
22. Invalid negative-speed rejection.
23. A 5,000-step finite-state simulation run.

Several checks are bundled as individual assertions; the executable reports the aggregate assertion count.

## 2. Reproducible host commands

Linux/GCC:

```bash
./build_host_tests.sh
```

Windows/MSVC (run from Visual Studio Developer PowerShell or x64 Native Tools Command Prompt):

```cmd
build_host_tests.cmd
```

QNX SDP 8.0 (run from QNX Local Terminal):

```cmd
build.cmd
```

## 3. Evidence completed in the current environment

The full host regression command `./build_host_tests.sh` completed with both GCC and Clang using strict C11 warnings enabled (`-Wall -Wextra -Wpedantic -Werror`):

| Test executable | Assertions passed | Failed |
|---|---:|---:|
| `test_evps_model` | 21 | 0 |
| `test_evps_integrity` | 16 | 0 |
| `test_ev14_model` | 39 | 0 |
| **Total** | **76** | **0** |

Additional EV14 checks:

- AddressSanitizer + UndefinedBehaviorSanitizer build and execution (GCC): 39 passed, 0 failed; no sanitizer report observed.
- Clang static analyzer (`clang --analyze`) on `src/ev14_model.c` and `src/vehicle_dynamics_14dof.c`: no diagnostics.
- Standalone host executable built with strict GCC warnings.
- 3.0 s scenario completed with a 1 ms RK4 integration step and 300 logged samples at 10 ms intervals. Inputs: 40 km/h initial speed, 2-degree road-wheel steering, 80 Nm front and 110 Nm rear motor-shaft torque.
- Example output summary: final speed 17.690 m/s (63.7 km/h), peak absolute yaw rate 11.792 deg/s, peak absolute roll 1.916 degrees, peak absolute pitch 0.687 degrees, and tyre normal loads between 3,732.9 N and 6,269.3 N.
- The scenario is illustrative open-loop excitation. The outputs are simulation results, not validated vehicle measurements.

## 4. QNX and Windows tests still required

The QNX compiler and VMware guest were not available to the current authoring environment. Although `build.cmd` now includes the new standalone executable, **QNX compilation and target runtime have not yet been verified**. MSVC regression has also not yet been run in the user's Windows environment.

After downloading the v0.4.2 package:

1. Run `build_host_tests.cmd` from the Visual Studio Developer environment.
2. Open the QNX Local Terminal and run `build.cmd`.
3. Confirm the three legacy executables still build, and confirm the new `build\\vehicle_dynamics_14dof` executable is produced.
4. Deploy the new executable to the QNX VMware target and run the same deterministic scenario used for the host test.
5. Compare host and QNX output within an explicitly agreed numerical tolerance.
6. Sweep road friction, steering, torque, braking and road-bump amplitude; archive output logs.
7. Perform timestep convergence checks (1 ms vs 0.5 ms vs 0.25 ms) and compare integrated observables.
8. Add regression reference traces before integrating EV14 with the legacy IPC processes.

Example target scenario:

```sh
./vehicle_dynamics_14dof 3 40 2 80 110 > ev14_qnx_run.csv
```

## 5. Claims boundary

The 76 host assertions and sanitizer run demonstrate software-level behaviour for the implemented equations and chosen parameters. They do not prove model fidelity against a real vehicle, tyre accuracy, complete suspension kinematics, closed-loop stability, QNX runtime correctness, deterministic execution time, hard-real-time performance, or ISO 26262 / ASIL compliance. The 700 V / 84 kWh EV14 parameter configuration is not integrated into the legacy 330-380 V battery plant.
