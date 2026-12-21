@echo off
rem Started by Studio: RebuildStudio.cmd <process id> <level> [project folder]
setlocal
title Build scripts
echo Waiting for Studio to close...
:wait
"%SystemRoot%\System32\tasklist.exe" /fi "PID eq %~1" /fi "IMAGENAME eq Studio.exe" 2>nul | "%SystemRoot%\System32\find.exe" /i "Studio.exe" >nul
if not errorlevel 1 (
  "%SystemRoot%\System32\ping.exe" -n 2 127.0.0.1 >nul
  goto wait
)
call "%~dp0BuildStudio.cmd"
if errorlevel 1 (
  echo.
  echo The build failed. The first error above has the file and line.
  echo Studio opens again without the change.
  pause
)
cd /d "%~dp0.."
if "%~3"=="" (
  start "" "build\cmake\bgfx\Studio.exe" --open "%~2"
) else (
  start "" "build\cmake\bgfx\Studio.exe" --project "%~3" --open "%~2"
)
