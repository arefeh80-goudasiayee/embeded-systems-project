@echo off
cd /d "%~dp0"
start "Vital Monitor API" /D "%~dp0" ".venv\Scripts\python.exe" app.py
start "Vital Monitor Ingress" /D "%~dp0" powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-ingress.ps1"
echo Open http://127.0.0.1:8000/ after the two windows start.
