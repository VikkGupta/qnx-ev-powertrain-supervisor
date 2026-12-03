@echo off
setlocal
if not defined QNX_HOST (
  echo ERROR: QNX environment is not configured.
  echo Run: call "C:\Users\Vikunt\qnx800\qnxsdp-env.bat"
  exit /b 2
)
where qcc >nul 2>nul
if errorlevel 1 (
  echo ERROR: qcc not found. Check QNX_HOST and PATH.
  exit /b 2
)
if not exist build\qnx mkdir build\qnx
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon src\evg_plant.c src\evg_guardian.c app\evg_qnx_rt_main.c -lm -o build\qnx\evg_qnx_rt_app
if errorlevel 1 exit /b %ERRORLEVEL%
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon tests\test_schedule_math.c -o build\qnx\test_schedule_math
if errorlevel 1 exit /b %ERRORLEVEL%
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon tests\test_guardian_time.c -o build\qnx\test_guardian_time
if errorlevel 1 exit /b %ERRORLEVEL%
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon src\evg_guardian.c tests\test_guardian.c -lm -o build\qnx\test_guardian
if errorlevel 1 exit /b %ERRORLEVEL%
echo QNX v0.7.1 guardian test completed: build\qnx\test_guardian
echo QNX v0.7.1 runtime build completed: build\qnx\evg_qnx_rt_app
echo QNX v0.7.1 schedule-math test completed: build\qnx\test_schedule_math
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon src\evg_plant.c tests\test_plant_vmodel.c -lm -o build\qnx\test_plant_vmodel
if errorlevel 1 exit /b %ERRORLEVEL%
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Icommon src\evg_plant.c src\evg_guardian.c tests\test_v071_regression.c -lm -o build\qnx\test_v071_regression
if errorlevel 1 exit /b %ERRORLEVEL%
endlocal

echo QNX v0.7.1 guardian-time test completed: build\qnx\test_guardian_time
