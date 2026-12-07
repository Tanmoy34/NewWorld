@echo off
setlocal
call "%~dp0Scripts\Env.bat"

REM Optional map override: PlayStandalone.bat /Game/TopDown/Lvl_TopDown
set "MAP=%~1"
if "%MAP%"=="" set "MAP=/Game/TopDown/Lvl_TopDown"

echo ========================================
echo  Play CivSim  (Standalone Game)
echo ========================================
echo Project: %UPROJECT%
echo Map:     %MAP%
echo.

if not exist "%EDITOR%" (
  echo ERROR: UnrealEditor.exe not found at:
  echo   %EDITOR%
  pause
  exit /b 1
)

start "" "%EDITOR%" "%UPROJECT%" %MAP% -game -windowed -ResX=1280 -ResY=720 -log
echo Launched standalone game window.
exit /b 0
