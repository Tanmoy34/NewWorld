@echo off
setlocal
call "%~dp0Scripts\Env.bat"

echo ========================================
echo  Open CivSim in Unreal Editor
echo ========================================
echo Project: %UPROJECT%
echo Engine:  %UE_ROOT%
echo.

if not exist "%EDITOR%" (
  echo ERROR: UnrealEditor.exe not found at:
  echo   %EDITOR%
  pause
  exit /b 1
)

start "" "%EDITOR%" "%UPROJECT%" -ModelContextProtocolStartServer -log
echo Editor launching (MCP server enabled on http://127.0.0.1:8000/mcp).
exit /b 0
