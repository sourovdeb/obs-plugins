@echo off
setlocal
set "STUDIO_OBS=%ProgramFiles%\obs-studio\bin\64bit\obs64.exe"
if not exist "%STUDIO_OBS%" (
  echo OBS executable not found. Ask your agent to update this path.
  pause
  exit /b 1
)
tasklist /FI "IMAGENAME eq obs64.exe" | find /I "obs64.exe" >nul
if not errorlevel 1 (
  echo OBS is running. Select the SD Studio collection there.
  pause
  exit /b 0
)
start "" /D "%ProgramFiles%\obs-studio\bin\64bit" "%STUDIO_OBS%" --profile "SD Recording 1080p30" --collection "SD Studio"
endlocal
