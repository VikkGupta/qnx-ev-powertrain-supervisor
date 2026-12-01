# v0.4.2 release test report

**Release:** QNX Integrated Vehicle Dynamics & Motion Supervisor 0.4.2
**Date:** 2026-12-01
**Status:** Host regression passed; target verification pending

## Scope verified

- Legacy v0.4 physical-model and integrity regression retained.
- New portable C11 EV14 14-DOF model built with strict GCC diagnostics.
- New EV14 trajectory-point feasibility gate exercised by unit tests.
- Host regression passed with both GCC and Clang under strict C11 warnings.
- Clang static analyzer reported no diagnostics for the two EV14 implementation translation units.
- Standalone 14-DOF scenario runner compiled and exercised on the host.
- EV14 unit tests run under AddressSanitizer and UndefinedBehaviorSanitizer.

## Results

| Check | Result |
|---|---:|
| Legacy physical-model assertions | 21 passed / 0 failed |
| Legacy integrity assertions | 16 passed / 0 failed |
| EV14 model and motion-gate assertions | 39 passed / 0 failed |
| **Full host regression (GCC)** | **76 passed / 0 failed** |
| **Full host regression (Clang)** | **76 passed / 0 failed** |
| EV14 ASan/UBSan run | 39 passed / 0 failed; no report observed |
| 3 s host simulation | Completed; 3,000 integration steps; 300 logged samples |

## Example scenario

Command:

```bash
./build/vehicle_dynamics_14dof_host 3 40 2 80 110
```

Meaning: 3 seconds, initial speed 40 km/h, road-wheel steering 2 degrees, front motor-shaft torque 80 Nm and rear motor-shaft torque 110 Nm. RK4 integration is 1 ms; output sample interval is 10 ms.

Observed simulation summary:

| Metric | Value |
|---|---:|
| Final speed | 17.690 m/s (63.7 km/h) |
| Peak absolute yaw rate | 11.792 deg/s |
| Peak absolute roll | 1.916 deg |
| Peak absolute pitch | 0.687 deg |
| Tire normal load range | 3,732.9–6,269.3 N |

These are example simulation outputs, not experimental or vehicle-correlation data.

## Not yet verified

- Windows/MSVC host regression.
- QNX SDP 8.0 compilation.
- QNX VMware target deployment and runtime.
- Host-to-QNX numerical equivalence.
- Timestep convergence and broad parameter/fault sweeps.
- Real-vehicle model correlation.
- EV14 IPC integration with the existing protocol-v3 services.

## Release interpretation

v0.4.2 is ready for **host-level testing and initial QNX target bring-up**. The C11 EV14 plant and feasibility functions are implemented. The new subsystem remains standalone; the legacy QNX services remain on protocol v3. This release is not a closed-loop trajectory controller, a production controller, an ASIL-rated implementation or a hard-real-time validated system.
