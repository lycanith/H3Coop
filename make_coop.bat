@echo off
rem Builds the mod, puts it into a copy of your game and asks whether to install it.
cd /d "%~dp0"
set PY=python\python.exe
if not exist "%PY%" set PY=python
"%PY%" make_coop.py %*
pause
