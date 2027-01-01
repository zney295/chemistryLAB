@echo off
setlocal
python "%~dp0Scripts\connect_ue5.py" %*
if errorlevel 1 (
  echo ConnectUE failed. See the message above.
  if "%~1"=="" pause
  exit /b 1
)
