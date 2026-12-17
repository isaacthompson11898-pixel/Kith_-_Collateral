@echo off
setlocal
cd /d "%~dp0"
where python >nul 2>nul || (echo Python not found on PATH. & pause & exit /b 1)
:menu
echo.
echo ===== Kith ^& Collateral ROLLBACK =====
echo  1. List safepoints
echo  2. What changed since the latest safepoint?
echo  3. Take a safepoint now
echo  4. Roll back to the latest safepoint
echo  5. Roll back to a safepoint I choose
echo  6. Quit
set /p choice=Pick 1-6: 
if "%choice%"=="1" python tools\safepoint.py list
if "%choice%"=="2" python tools\safepoint.py diff
if "%choice%"=="3" (set /p lbl=Label for this safepoint: & call python tools\safepoint.py save "%%lbl%%")
if "%choice%"=="4" python tools\safepoint.py restore latest
if "%choice%"=="5" (python tools\safepoint.py list & set /p sp=Paste the safepoint name: & call python tools\safepoint.py restore "%%sp%%")
if "%choice%"=="6" exit /b 0
goto menu
