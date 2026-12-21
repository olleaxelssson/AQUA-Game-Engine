@echo off
setlocal
cd /d "%~dp0build\cmake\bgfx" || exit /b 1
if "%~1"=="" (
  .\Emberline.exe --d3d11
) else (
  .\Emberline.exe %*
)
