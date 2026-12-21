@echo off
setlocal
cd /d "%~dp0build\cmake\bgfx" || exit /b 1
if "%~1"=="" (
  Highland.exe --d3d11
) else (
  Highland.exe %*
)
