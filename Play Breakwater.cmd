@echo off
setlocal
cd /d "%~dp0" || exit /b 1
.\AQUA.exe --project "%~dp0Projects\Breakwater" --play %*
