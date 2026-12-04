@echo off
REM Shared paths for CivSim Unreal scripts
set "UE_ROOT=C:\Tanmoy\Engine\UE_5.8"
set "PROJECT_ROOT=%~dp0.."
for %%I in ("%PROJECT_ROOT%") do set "PROJECT_ROOT=%%~fI"
set "UPROJECT=%PROJECT_ROOT%\CivSim.uproject"
set "UBT=%UE_ROOT%\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
set "BUILD_BAT=%UE_ROOT%\Engine\Build\BatchFiles\Build.bat"
