@echo off
setlocal
call "%~dp0Scripts\Env.bat"

REM Default: Development. Override with arg, e.g. Build.bat Shipping
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Development"

echo ========================================
echo  Build CivSim binaries  [%CONFIG%]
echo ========================================
echo Project: %UPROJECT%
echo Engine:  %UE_ROOT%
echo.

if not exist "%BUILD_BAT%" (
  echo ERROR: Build.bat not found at:
  echo   %BUILD_BAT%
  pause
  exit /b 1
)

call "%BUILD_BAT%" CivSimEditor Win64 %CONFIG% -Project="%UPROJECT%" -WaitMutex -FromMsBuild
set "ERR=%ERRORLEVEL%"

if %ERR% neq 0 (
  echo.
  echo FAILED: Build exited with code %ERR%
  pause
  exit /b %ERR%
)

echo.
echo DONE: CivSimEditor Win64 %CONFIG% build finished.
pause
exit /b 0
