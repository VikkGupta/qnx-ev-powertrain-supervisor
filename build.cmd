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
set QNXFLAGS=-Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon

echo [1/11] Building shared legacy EVPS model...
qcc %QNXFLAGS% -c src\evps_model.c -o build\evps_model.o
if errorlevel 1 exit /b 1

echo [2/11] Building legacy integrity observer...
qcc %QNXFLAGS% -c src\evps_integrity.c -o build\evps_integrity.o
if errorlevel 1 exit /b 1

echo [3/11] Building 14-DOF vehicle dynamics model...
qcc %QNXFLAGS% -c src\ev14_model.c -o build\ev14_model.o
if errorlevel 1 exit /b 1

echo [4/11] Building EV14 700-V battery and dual-motor powertrain...
qcc %QNXFLAGS% -c src\ev14_powertrain.c -o build\ev14_powertrain.o
if errorlevel 1 exit /b 1

echo [5/11] Building EV14 motion supervisor / integrity observer...
qcc %QNXFLAGS% -c src\ev14_supervisor.c -o build\ev14_supervisor.o
if errorlevel 1 exit /b 1

echo [6/11] Building integrated vehicle-motion system interface...
qcc %QNXFLAGS% -c src\vehicle_motion_system.c -o build\vehicle_motion_system.o
if errorlevel 1 exit /b 1

echo [7/11] Building legacy vehicle_plant...
qcc %QNXFLAGS% src\vehicle_plant.c build\evps_model.o -lm -o build\vehicle_plant
if errorlevel 1 exit /b 1

echo [8/11] Building legacy powertrain_limits...
qcc %QNXFLAGS% src\powertrain_limits.c build\evps_model.o -lm -o build\powertrain_limits
if errorlevel 1 exit /b 1

echo [9/11] Building legacy vehicle_supervisor...
qcc %QNXFLAGS% src\vehicle_supervisor.c build\evps_model.o build\evps_integrity.o -lm -o build\vehicle_supervisor
if errorlevel 1 exit /b 1

echo [10/11] Building standalone 14-DOF scenario runner...
qcc %QNXFLAGS% src\vehicle_dynamics_14dof.c build\ev14_model.o -lm -o build\vehicle_dynamics_14dof
if errorlevel 1 exit /b 1

echo [11/11] Building integrated 14-DOF + 700-V powertrain + supervisor + telemetry...
qcc %QNXFLAGS% src\vehicle_motion_supervisor.c build\ev14_model.o build\ev14_powertrain.o build\ev14_supervisor.o build\vehicle_motion_system.o -lm -o build\vehicle_motion_system
if errorlevel 1 exit /b 1

echo.
echo QNX x86_64 build complete. Executables are in build\.
echo Integrated executable: build\vehicle_motion_system
echo It writes schema-v1 CSV telemetry to stdout; redirect stdout to a .csv file on QNX.
exit /b 0
