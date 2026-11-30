# v0.4 validation plan

## 1. Host-side tests

Run `build_host_tests.cmd` from Visual Studio Developer PowerShell or x64 Native Tools Command Prompt. It builds and runs both test executables.

### Physical model tests

The existing 21 tests cover OCV, resistance, efficiency, battery torque conversion, Thevenin terminal-power solution, and lumped thermal-step boundaries.

### Integrity tests

The new integrity suite covers:

1. A nominal 10,000-sample synthetic trace does not produce persistent residual flags.
2. Observer temperature remains finite and within nominal bounds.
3. Nominal thermal and voltage-model residuals remain below initial thresholds.
4. Persistent 8 C temperature under-reporting produces the thermal flag with the expected negative sign.
5. A 3 kW motor/battery conversion inconsistency becomes persistent.
6. An in-range 5 V voltage-channel bias becomes persistent.
7. A sample sequence gap is reported.

The host tests validate deterministic module behaviour. They do not prove real-world detection performance.

## 2. QNX build and integration

1. Run `build.cmd` using the QNX Local Terminal.
2. Confirm all three applications are built for QNX x86_64.
3. Stop all previous-version application processes.
4. Deploy all three v0.4 executables together.
5. Start `powertrain_limits`, then `vehicle_supervisor`, then run `vehicle_plant 100`.
6. Confirm the supervisor reports residual values and no unexpected persistent flags in the nominal profile.
7. Run `vehicle_plant 10000` and capture the full output.

## 3. Nominal residual checks

The current nominal profile should establish a baseline distribution for:

- thermal residual;
- Thevenin voltage residual;
- terminal-power channel residual;
- motor/battery conversion residual;
- SOC/current residual.

The thresholds in `evps_integrity.h` are provisional engineering values. Preserve the observed maxima and distributions before attempting to interpret them as detection thresholds.

## 4. Explicit non-goals for v0.4

- No controlled plant sensor-bias injection is included yet.
- No fault-isolation classification is claimed.
- No confidence or probability score is produced.
- No AI model is included.
- Residual flags do not automatically derate torque or change the supervisory mode.
- No wall-clock 100 Hz scheduling or hard-real-time claim is made.

## 5. Evidence to preserve

- Host test output for both test executables.
- QNX build output.
- 100-cycle QNX integration output.
- 10,000-cycle nominal run log.
- Maximum absolute residual per channel.
- Immediate and persistent flag counts.
- Observer final temperature vs evaluator-only plant temperature in the host-side analysis log.

The observer-to-ground-truth comparison is for offline evaluation only. The observer itself must only receive the sensor-visible message fields.
