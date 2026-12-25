@echo off
rem The password for the detour, when two homes can not connect directly: typed in once on each PC, never shown.
cd /d "%~dp0.."
set PY=python\python.exe
if not exist "%PY%" set PY=python
"%PY%" tools\group_password.py
echo.
pause
