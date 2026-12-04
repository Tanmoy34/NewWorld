@echo off
setlocal
REM Test / first-time setup: generate VS files then compile editor binaries
cd /d "%~dp0"

echo ========================================
echo  CivSim hybrid setup + compile test
echo ========================================
echo.

call "%~dp01_GenerateProjectFiles.bat"
if errorlevel 1 exit /b 1

echo.
call "%~dp02_Build.bat" Development
if errorlevel 1 exit /b 1

echo.
echo ========================================
echo  SUCCESS: Project files + binaries ready
echo ========================================
echo Next:
echo   Scripts\3_PlayStandalone.bat
echo   or open CivSim.sln in Visual Studio
exit /b 0
