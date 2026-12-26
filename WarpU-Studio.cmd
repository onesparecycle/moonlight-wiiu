@echo off
setlocal
cd /d "%~dp0"
if exist .venv\Scripts\python.exe goto deps
py -3.12 -m venv .venv || py -3.11 -m venv .venv || goto failed
:deps
fc /b tools\requirements-lab.txt .venv\warpu-installed.txt >nul 2>&1 && goto launch
.venv\Scripts\python.exe -m pip install -r tools\requirements-lab.txt || goto failed
copy /y tools\requirements-lab.txt .venv\warpu-installed.txt >nul || goto failed
:launch
.venv\Scripts\python.exe tools\studio.py || goto failed
exit /b 0
:failed
echo Check Python 3.12 and the installation output above.
pause
exit /b 1
