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

echo [1/3] Building vehicle_plant...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon -o build\vehicle_plant src\vehicle_plant.c
if errorlevel 1 exit /b 1

echo [2/3] Building powertrain_limits...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon -o build\powertrain_limits src\powertrain_limits.c
if errorlevel 1 exit /b 1

echo [3/3] Building vehicle_supervisor...
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon -o build\vehicle_supervisor src\vehicle_supervisor.c
if errorlevel 1 exit /b 1

echo.
echo Build complete. These are QNX x86_64 executables, not Windows programs.
echo Outputs: build\vehicle_plant, build\powertrain_limits, build\vehicle_supervisor
exit /b 0
