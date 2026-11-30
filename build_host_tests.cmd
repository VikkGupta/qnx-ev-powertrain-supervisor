@echo off
setlocal

where cl >nul 2>nul
if errorlevel 1 (
    echo ERROR: MSVC cl was not found.
    echo Open a Visual Studio Developer PowerShell or x64 Native Tools Command Prompt.
    exit /b 1
)

if not exist build mkdir build

echo [1/2] Compiling portable EVPS physical-model tests...
cl /nologo /std:c11 /W4 /Icommon tests\test_evps_model.c src\evps_model.c /Fe:build\test_evps_model.exe
if errorlevel 1 exit /b 1

echo [2/2] Compiling cross-domain integrity tests...
cl /nologo /std:c11 /W4 /Icommon /Itests\qnx_mock tests\test_evps_integrity.c src\evps_integrity.c src\evps_model.c /Fe:build\test_evps_integrity.exe
if errorlevel 1 exit /b 1

echo.
echo Running physical-model unit tests...
build\test_evps_model.exe
if errorlevel 1 exit /b 1

echo.
echo Running cross-domain integrity tests...
build\test_evps_integrity.exe
if errorlevel 1 exit /b 1

echo.
echo All host-side v0.4 tests passed.
exit /b 0
