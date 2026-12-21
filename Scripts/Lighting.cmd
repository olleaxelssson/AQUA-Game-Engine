@echo off
setlocal
cd /d "%~dp0..\build\cmake\bgfx" || exit /b 1
example-18-ibl.exe --d3d11 %*
