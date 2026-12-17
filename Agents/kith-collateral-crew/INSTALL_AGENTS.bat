@echo off
REM Install the studio's Codex definitions, preserving existing customizations.
setlocal
where python >nul 2>nul
if errorlevel 1 (
  echo Install FAILED: Python 3.11 or newer must be on PATH.
  exit /b 1
)
python "%~dp0install_codex_agents.py"
exit /b %errorlevel%
