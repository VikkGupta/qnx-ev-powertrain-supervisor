@echo off
setlocal
cd /d "%~dp0.."
call scripts\build_v08.cmd
if errorlevel 1 exit /b 1
python fi\run_target.py %*
exit /b %ERRORLEVEL%
