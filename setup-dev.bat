@echo off
rem Gets this PC ready to change the mod. Double-click me; safe to run again.
cd /d "%~dp0"
set PY=python\python.exe
if not exist "%PY%" set PY=python
"%PY%" setup_dev.py %*
