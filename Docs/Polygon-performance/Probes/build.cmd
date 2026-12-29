@echo off
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d %~dp0
set R=D:\Github\Engine
set B=%R%\build\engine
set F=/nologo /DWIN32 /D_WINDOWS /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /EHsc /O2 /Ob2 /DNDEBUG /DBX_CONFIG_DEBUG=0 /DBGFX_CONFIG_DEBUG_ANNOTATION=0 /DBGFX_CONFIG_MULTITHREADED=1 /DJPH_DEBUG_RENDERER /DJPH_FLOATING_POINT_EXCEPTIONS_ENABLED /DJPH_OBJECT_LAYER_BITS=32 /DJPH_OBJECT_STREAM /DJPH_PROFILE_ENABLED /std:c++20 /Zc:__cplusplus /Zc:preprocessor /MD /bigobj /I. /I%R%\Runtime\src /I%R%\Runtime\include /I%R%\Runtime\tests /I%R%\ThirdParty\bgfx\include /I%R%\ThirdParty\bx\include /I%R%\ThirdParty\bx\include\compat\msvc /I%R%\ThirdParty\bgfx\3rdparty\meshoptimizer\src /I%R%\ThirdParty\JoltPhysics /I%R%\ThirdParty\bimg\include
set L=%B%\Runtime\EngineRuntime.lib %B%\deps\cmake\bgfx\bgfx.lib %B%\deps\cmake\bimg\bimg.lib %B%\deps\cmake\bx\bx.lib %B%\Runtime\jolt\Jolt.lib psapi.lib winmm.lib mfuuid.lib shlwapi.lib ws2_32.lib sapi.lib ole32.lib user32.lib gdi32.lib shell32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib d3d11.lib
if not "%1"=="bench" (cl %F% /c lighting.cpp || exit /b 1)
cl %F% /c bench.cpp || exit /b 1
link /nologo /OUT:lab.exe bench.obj lighting.obj %L%
