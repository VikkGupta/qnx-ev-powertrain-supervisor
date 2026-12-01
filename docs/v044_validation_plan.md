# v0.4.4 validation plan

## Required host gates

1. Run `build_host_tests.cmd` under Visual Studio Developer PowerShell (MSVC).
2. Run `./build_host_tests.sh` with GCC and Clang.
3. Run the deterministic C API monkey harness: 89/89 checks, zero findings.
4. Run 11 invalid CLI cases: all rejected with a non-zero exit code.
5. Run 11 CSV parser cases: valid baseline accepted; all malformed/unsupported cases rejected.
6. Run four integrated manoeuvre scenarios and validate their schema-v1 CSV telemetry.
7. Run Clang AddressSanitizer and UndefinedBehaviorSanitizer on the C API monkey harness.
8. Run Clang static analysis on the integrated C sources.

## Required QNX gates

1. Build `vehicle_motion_system` with QNX SDP 8.0 `qcc` using `build.cmd`.
2. Build the offline C monkey harness with `build_qnx_monkey_test.cmd`.
3. Deploy `vehicle_motion_system` and `vehicle_motion_monkey` to the QNX VMware guest.
4. Run the C monkey harness. Require 89/89 checks and zero findings; a non-zero exit indicates a failed gate.
5. Run straight acceleration, steering/acceleration and regenerative-braking scenarios.
6. Transfer each CSV by SCP and run `tools/validate_motion_telemetry.py` on Windows.
7. Compare matching host/QNX output rows by sequence, reporting maximum absolute error and RMSE per numeric signal and exact categorical agreement.
8. Exercise malformed step inputs on QNX and verify transactional non-mutation/recovery.

## Acceptance rule

Do not label v0.4.4 as QNX-validated until the target-specific build, C monkey harness, integrated runtime cases and telemetry validation have actually passed on QNX. Do not tag or merge to `main` before the QNX evidence and correlation report are reviewed.
