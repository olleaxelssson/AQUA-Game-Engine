@echo off
setlocal
cd /d "%~dp0build\cmake\bgfx" || exit /b 1
if "%~1"=="" (
  .\Slipline.exe --d3d11
) else (
  .\Slipline.exe %*
)
