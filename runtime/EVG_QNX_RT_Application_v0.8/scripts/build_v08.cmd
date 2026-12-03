@echo off
setlocal
cd /d "%~dp0.."
call scripts\build_qnx_runtime.cmd
if errorlevel 1 exit /b 1
qcc -Vgcc_ntox86_64 -std=c99 -O2 -Wall -Wextra -Werror -pedantic -DEVG_FI -Icommon src\evg_plant.c src\evg_guardian.c app\evg_qnx_rt_main.c -lm -o build\qnx\evg_qnx_rt_fi
if errorlevel 1 exit /b 1
echo V0.8 fault-injection build completed: build\qnx\evg_qnx_rt_fi
echo Normal runtime remains build\qnx\evg_qnx_rt_app (v0.7.1 behaviour)
exit /b 0
