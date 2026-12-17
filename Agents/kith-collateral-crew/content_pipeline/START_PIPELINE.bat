@echo off
setlocal
cd /d "%~dp0.."
python content_pipeline\run.py menu
if errorlevel 1 (
  echo.
  echo Pipeline exited with an error.
  pause
)
endlocal
