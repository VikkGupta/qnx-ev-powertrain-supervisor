@echo off
setlocal
where cl >nul 2>nul
if errorlevel 1 (
    echo ERROR: MSVC cl was not found. Open Visual Studio Developer PowerShell.
    exit /b 1
)
if not exist build mkdir build

 echo [1/2] Building deterministic EV14 C API monkey harness...
cl /nologo /std:c11 /W4 /Icommon tests\test_ev14_monkey.c src\ev14_model.c src\ev14_powertrain.c src\ev14_supervisor.c src\vehicle_motion_system.c /Fe:build\test_ev14_monkey.exe
if errorlevel 1 exit /b 1

 echo [2/2] Building integrated host simulator...
cl /nologo /std:c11 /W4 /Icommon src\vehicle_motion_supervisor.c src\ev14_model.c src\ev14_powertrain.c src\ev14_supervisor.c src\vehicle_motion_system.c /Fe:build\vehicle_motion_system_host.exe
if errorlevel 1 exit /b 1

python tools\run_ev14_monkey.py --root . --c-harness build\test_ev14_monkey.exe --host-exe build\vehicle_motion_system_host.exe
set TEST_RC=%ERRORLEVEL%
if %TEST_RC% EQU 2 (
    echo.
    echo MONKEY TEST COMPLETED WITH FINDINGS. Review results\reports\v044_monkey_test.json.
    exit /b 2
)
if not %TEST_RC% EQU 0 exit /b %TEST_RC%
echo.
echo MONKEY TEST CLEAN.
exit /b 0
