@echo off
setlocal
cd /d "%~dp0.."
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cmake -S . -B build\engine -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build\engine --parallel 8 || exit /b 1
ctest --test-dir build\engine --output-on-failure || exit /b 1
