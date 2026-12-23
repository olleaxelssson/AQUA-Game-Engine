@echo off
rem Builds the scripts for AQUA and for exported games. AQUA runs this and can stay open.
setlocal
cd /d "%~dp0.."
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cmake --build build --parallel 8 --target GameScripts Player || exit /b 1
