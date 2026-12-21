@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if "%~1"=="" (
  build\cmake\bgfx\Studio.exe
) else (
  build\cmake\bgfx\Studio.exe %*
)
