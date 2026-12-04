@echo off
setlocal
call "%~dp0Env.bat"

echo ========================================
echo  Generate Visual Studio project files
echo ========================================
echo Project: %UPROJECT%
echo Engine:  %UE_ROOT%
echo.

if not exist "%UBT%" (
  echo ERROR: UnrealBuildTool not found at:
  echo   %UBT%
  exit /b 1
)

"%UBT%" -projectfiles -project="%UPROJECT%" -game -rocket -progress
set "ERR=%ERRORLEVEL%"

if %ERR% neq 0 (
  echo.
  echo FAILED: GenerateProjectFiles exited with code %ERR%
  exit /b %ERR%
)

echo.
echo DONE: Visual Studio files generated.
echo Open: %PROJECT_ROOT%\CivSim.sln
exit /b 0
