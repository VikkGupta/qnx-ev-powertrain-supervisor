# EVG QNX RT Application v0.7 — guardian-only integration candidate

This package is based on the v0.6.2 V-model test source. Read `docs/V0.7_GUARDIAN_REQUIREMENTS.md` before use.

## Quick start (Windows CMD)

1. Extract folder to `C:\QNX\EVG_QNX_RT_Application_v0.7`. Keep v0.6.2 intact.
2. Start the existing QNX 8 VMware VM at 192.168.12.128.
3. Ensure QNX SDP environment is loaded (`where qcc` must succeed).
4. Execute:

```
cd /d C:\QNX\EVG_QNX_RT_Application_v0.7
scripts\v07_qnx.cmd
echo V07_EXIT=%ERRORLEVEL%
```

This builds, copies 4 binaries, runs QNX unit tests, runs three 30-second trials, downloads logs to `evidence\v07`, and verifies accounting. Expected unit test count for the new guardian is 39 (as verified on Linux GCC); QNX counts must be observed separately. QNX script may return 2 if timing fails, as in v0.6.2.

## Host check (optional)

```
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
if not exist build mkdir build
gcc -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon src\evg_guardian.c tests\test_guardian.c -lm -o build\test_guardian_host.exe
build\test_guardian_host.exe
```

## Verification evidence / status

- Linux GCC strict compilation of guardian unit tests and integrated runtime: PASS during package preparation.
- Linux guardian unit suite: 39 PASS / 0 FAIL.
- QNX v0.7 cross-build and runtime tests: NOT RUN by package author; user must execute.
- Previous QNX v0.6.2 V-model: 3 host suites PASS, 80/80 QNX unit tests PASS, runtime accounting 33/33 PASS, timing 1/3 trials PASS. This is baseline evidence, NOT v0.7 evidence.
- Physical torque actuator failsafe, JEV integration, independent MATLAB physics validation: NOT IMPLEMENTED/NOT VERIFIED.

**Important:** Original `scripts/vmodel_verify.py` and `scripts/vmodel_qnx.cmd` are retained for historical v0.6.2 only. Do not run them to verify v0.7. Use `scripts/v07_qnx.cmd`.
