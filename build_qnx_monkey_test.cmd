@echo off
setlocal
if not defined QNX_HOST (
    echo ERROR: Open the QNX Local Terminal first.
    exit /b 1
)
if not defined QNX_TARGET (
    echo ERROR: QNX_TARGET is not set.
    exit /b 1
)
where qcc >nul 2>nul
if errorlevel 1 exit /b 1
if not exist build mkdir build
set QNXFLAGS=-Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Wpedantic -g -Icommon

echo Building offline EV14 monkey harness for QNX x86_64...
qcc %QNXFLAGS% tests\test_ev14_monkey.c src\ev14_model.c src\ev14_powertrain.c src\ev14_supervisor.c src\vehicle_motion_system.c -lm -o build\vehicle_motion_monkey
if errorlevel 1 exit /b 1
echo Built build\vehicle_motion_monkey.
echo Deploy and execute it on the QNX VMware target; it does not access physical actuators.
exit /b 0
