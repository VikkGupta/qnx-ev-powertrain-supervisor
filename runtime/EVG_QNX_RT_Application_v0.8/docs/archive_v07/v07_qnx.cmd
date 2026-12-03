@echo off
setlocal EnableExtensions
cd /d "%~dp0.."
set "REMOTE=qnxuser@192.168.12.128"
set "TARGET=/data/home/qnxuser/EVG_QNX_RT_Application_v0.7"
if not exist evidence\v07 mkdir evidence\v07
call scripts\build_qnx_runtime.cmd
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
ssh -o MACs=hmac-sha2-512 %REMOTE% "mkdir -p %TARGET%/bin %TARGET%/logs"
if errorlevel 1 exit /b 1
scp -o MACs=hmac-sha2-512 build\qnx\evg_qnx_rt_app build\qnx\test_schedule_math build\qnx\test_guardian_time build\qnx\test_guardian %REMOTE%:%TARGET%/bin/
if errorlevel 1 exit /b 1
ssh -o MACs=hmac-sha2-512 %REMOTE% "cd %TARGET% && chmod +x bin/* && ./bin/test_schedule_math && ./bin/test_guardian_time && ./bin/test_guardian"
if errorlevel 1 (echo QNX UNIT TEST FAILURE & exit /b 1)
echo Running three independent 30-second trials.
for %%N in (01 02 03) do (
  ssh -o MACs=hmac-sha2-512 %REMOTE% "cd %TARGET% && ./bin/evg_qnx_rt_app --duration-sec 30 --scheduler rr --mode diagnostic > logs/v07_run%%N.txt 2>&1; rc=$?; echo RUN%%N_EXIT=$rc >> logs/v07_run%%N.txt; exit 0"
  if errorlevel 1 (echo REMOTE EXECUTION ERROR & exit /b 1)
  scp -o MACs=hmac-sha2-512 %REMOTE%:%TARGET%/logs/v07_run%%N.txt evidence\v07\
  if errorlevel 1 exit /b 1
)
python scripts\v07_check.py evidence\v07
exit /b %ERRORLEVEL%
