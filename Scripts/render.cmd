@echo off
setlocal
cd /d "%~dp0.."
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cmake -S ThirdParty\tinyrenderer -B build/cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_DISABLE_FIND_PACKAGE_OpenMP=ON || exit /b 1
cmake --build build/cpu || exit /b 1
cd build\cmake\bgfx
..\..\cpu\tinyrenderer.exe ..\..\..\ThirdParty\tinyrenderer\obj\boggie\body.obj ..\..\..\ThirdParty\tinyrenderer\obj\boggie\head.obj ..\..\..\ThirdParty\tinyrenderer\obj\boggie\eyes.obj
