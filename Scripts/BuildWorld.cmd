@echo off
setlocal
cd /d "%~dp0.."
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cmake -S ThirdParty\bgfx.cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DBX_DIR=%CD%\ThirdParty\bx" "-DBIMG_DIR=%CD%\ThirdParty\bimg" "-DBGFX_DIR=%CD%\ThirdParty\bgfx" -DBGFX_BUILD_TOOLS=OFF -DBGFX_INSTALL=OFF -DBGFX_BUILD_EXAMPLES=ON || exit /b 1
cmake --build build --parallel 8 --target Highland WorldChecks Studio Slipline SliplineChecks Emberline EmberlineChecks Firstlight FirstlightChecks Canopy || exit /b 1
