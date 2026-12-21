@echo off
setlocal
cd /d "%~dp0..\build\cmake\bgfx" || exit /b 1
example-01-cubes.exe --d3d11 %*
