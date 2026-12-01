@echo off
setlocal
where cl >nul 2>nul
if errorlevel 1 (
    echo ERROR: MSVC cl was not found. Open a Visual Studio Developer PowerShell or x64 Native Tools Command Prompt.
    exit /b 1
)
if not exist build mkdir build
if not exist results\raw mkdir results\raw

echo [1/7] Compiling legacy EVPS physical-model tests...
cl /nologo /std:c11 /W4 /Icommon tests\test_evps_model.c src\evps_model.c /Fe:build\test_evps_model.exe
if errorlevel 1 exit /b 1

echo [2/7] Compiling legacy EVPS integrity tests...
cl /nologo /std:c11 /W4 /Icommon /Itests\qnx_mock tests\test_evps_integrity.c src\evps_integrity.c src\evps_model.c /Fe:build\test_evps_integrity.exe
if errorlevel 1 exit /b 1

echo [3/7] Compiling EV14 vehicle model tests...
cl /nologo /std:c11 /W4 /Icommon tests\test_ev14_model.c src\ev14_model.c /Fe:build\test_ev14_model.exe
if errorlevel 1 exit /b 1

echo [4/7] Compiling EV14 integrated powertrain tests...
cl /nologo /std:c11 /W4 /Icommon tests\test_ev14_powertrain.c src\ev14_powertrain.c /Fe:build\test_ev14_powertrain.exe
if errorlevel 1 exit /b 1

echo [5/7] Compiling EV14 supervisor integrity tests...
cl /nologo /std:c11 /W4 /Icommon tests\test_ev14_supervisor.c src\ev14_powertrain.c src\ev14_supervisor.c /Fe:build\test_ev14_supervisor.exe
if errorlevel 1 exit /b 1

echo [6/7] Compiling integrated vehicle-motion tests and runner...
cl /nologo /std:c11 /W4 /Icommon tests\test_vehicle_motion_system.c src\ev14_model.c src\ev14_powertrain.c src\ev14_supervisor.c src\vehicle_motion_system.c /Fe:build\test_vehicle_motion_system.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c11 /W4 /Icommon src\vehicle_motion_supervisor.c src\ev14_model.c src\ev14_powertrain.c src\ev14_supervisor.c src\vehicle_motion_system.c /Fe:build\vehicle_motion_system_host.exe
if errorlevel 1 exit /b 1

echo.
echo Running host regression suites...
build\test_evps_model.exe
if errorlevel 1 exit /b 1
build\test_evps_integrity.exe
if errorlevel 1 exit /b 1
build\test_ev14_model.exe
if errorlevel 1 exit /b 1
build\test_ev14_powertrain.exe
if errorlevel 1 exit /b 1
build\test_ev14_supervisor.exe
if errorlevel 1 exit /b 1
build\test_vehicle_motion_system.exe
if errorlevel 1 exit /b 1

echo.
echo Generating integrated host reference telemetry...
build\vehicle_motion_system_host.exe 3 40 2 0.35 0 0.95 > results\raw\v044_host_reference.csv
if errorlevel 1 exit /b 1

where python >nul 2>nul
if errorlevel 1 (
    echo ERROR: Python 3 is required for parameter, telemetry, scenario, dashboard and monkey validation.
    exit /b 1
)
python tools\check_ev14_parameter_consistency.py
if errorlevel 1 exit /b 1
python tools\validate_motion_telemetry.py results\raw\v044_host_reference.csv
if errorlevel 1 exit /b 1
python tools\run_host_scenarios.py
if errorlevel 1 exit /b 1
python tools\build_dashboard.py
if errorlevel 1 exit /b 1

echo [7/7] Compiling and running the EV14 deterministic monkey gate...
cl /nologo /std:c11 /W4 /Icommon tests\test_ev14_monkey.c src\ev14_model.c src\ev14_powertrain.c src\ev14_supervisor.c src\vehicle_motion_system.c /Fe:build\test_ev14_monkey.exe
if errorlevel 1 exit /b 1
python tools\run_ev14_monkey.py --root . --c-harness build\test_ev14_monkey.exe --host-exe build\vehicle_motion_system_host.exe
if errorlevel 1 exit /b 1

echo.
echo All v0.4.4 MSVC regression, monkey, telemetry, scenario and dashboard checks passed.
exit /b 0
