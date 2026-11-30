@echo off
setlocal

if not defined QNX_HOST (
    echo ERROR: QNX_HOST is not set. Open the VS Code QNX Local Terminal first.
    exit /b 1
)
if not defined QNX_TARGET (
    echo ERROR: QNX_TARGET is not set. Select the installed SDP in QNX Toolkit.
    exit /b 1
)
where qcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: qcc is not on PATH. Use QNX Commands ^> Open QNX Local Terminal.
    exit /b 1
)

if not exist build mkdir build

echo [1/5] Building shared physical-model module...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon -c src\evps_model.c -o build\evps_model.o
if errorlevel 1 exit /b 1

echo [2/5] Building supervisor integrity module...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon -c src\evps_integrity.c -o build\evps_integrity.o
if errorlevel 1 exit /b 1

echo [3/5] Building vehicle_plant...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon src\vehicle_plant.c build\evps_model.o -lm -o build\vehicle_plant
if errorlevel 1 exit /b 1

echo [4/5] Building powertrain_limits...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon src\powertrain_limits.c build\evps_model.o -lm -o build\powertrain_limits
if errorlevel 1 exit /b 1

echo [5/5] Building vehicle_supervisor...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon src\vehicle_supervisor.c build\evps_model.o build\evps_integrity.o -lm -o build\vehicle_supervisor
if errorlevel 1 exit /b 1

echo.
echo Build complete. QNX x86_64 executables are in build\.
echo Note: run build_host_tests.cmd separately to execute portable model unit tests on Windows.
exit /b 0
