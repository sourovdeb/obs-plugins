@echo off
cd /d "%~dp0"
if "%~1"=="" (py -3 server.py) else (py -3 server.py --episode "%~1")
pause
