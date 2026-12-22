@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if "%~1"=="" (
  .\AQUA.exe
) else (
  .\AQUA.exe %*
)
