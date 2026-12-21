@echo off
setlocal
cd /d "%~dp0" || exit /b 1
build\cmake\bgfx\Studio.exe --project "%~dp0Projects\Breakwater" --play %*
