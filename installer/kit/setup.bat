@echo off
rem H3-Linked one-click setup: double-click me.
cd /d "%~dp0"
if exist "%~dp0python\python.exe" (
  "%~dp0python\python.exe" "%~dp0setup.py"
) else (
  python "%~dp0setup.py"
)
