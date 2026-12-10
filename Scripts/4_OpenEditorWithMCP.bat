@echo off
setlocal
call "%~dp0Env.bat"

echo ========================================
echo  Open Unreal Editor + start MCP server
echo ========================================
echo Project: %UPROJECT%
echo MCP:     http://127.0.0.1:8010/mcp
echo.

if not exist "%EDITOR%" (
  echo ERROR: UnrealEditor.exe not found at:
  echo   %EDITOR%
  exit /b 1
)

start "" "%EDITOR%" "%UPROJECT%" -ModelContextProtocolStartServer -ModelContextProtocolPort=8010 -log
echo Editor launching. Wait until MCP is listening on port 8010, then reload MCP in Cursor.
exit /b 0
