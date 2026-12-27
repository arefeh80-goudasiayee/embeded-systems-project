@echo off
setlocal
cd /d "%~dp0"

if not exist ".venv\Scripts\python.exe" (
  echo Creating a local Python environment...
  py -m venv .venv
  if errorlevel 1 goto failed
)

if not exist ".venv\packages-ready" (
  echo Installing the free Python packages needed by the demo...
  ".venv\Scripts\python.exe" -m pip install -r requirements.txt
  if errorlevel 1 goto failed
  type nul > ".venv\packages-ready"
)

".venv\Scripts\python.exe" demo_mode.py
goto done

:failed
echo Setup did not finish. Check that Python is installed and internet is available for the first package install.
pause

:done
endlocal
