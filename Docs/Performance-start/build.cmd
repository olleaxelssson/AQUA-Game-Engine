@echo off
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set R=D:\Github\Engine
set B=%R%\build\engine
set F=/nologo /DWIN32 /D_WINDOWS /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /EHsc /O2 /Ob2 /DNDEBUG /std:c++20 /MD /Zi /bigobj /I%R%\Runtime\include /I%R%\Runtime\tests /I%R%\ThirdParty\bgfx\include /I%R%\ThirdParty\bx\include /I%R%\ThirdParty\bx\include\compat\msvc
set L=%B%\Runtime\EngineRuntime.lib %B%\deps\cmake\bgfx\bgfx.lib %B%\deps\cmake\bimg\bimg.lib %B%\deps\cmake\bx\bx.lib %B%\Runtime\jolt\Jolt.lib psapi.lib winmm.lib mfuuid.lib shlwapi.lib ws2_32.lib sapi.lib ole32.lib user32.lib gdi32.lib shell32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib
if "%1"=="cpu" cl %F% cpu.cpp %R%\GameScripts\FlockingComponent.cpp %R%\GameScripts\AuraComponent.cpp %R%\GameScripts\HealthComponent.cpp /Fd:%1.pdb /Fo:%1_o\ /Fe:cpu.exe /link /DEBUG /OPT:REF %L%
if "%1"=="res" cl %F% res.cpp /Fd:%1.pdb /Fo:%1_o\ /Fe:res.exe /link /DEBUG /OPT:REF %L% d3d11.lib
if "%1"=="real" (cl %F% /MP8 /Z7 /c %R%\GameScripts\*.cpp /Fo:gs_o\ && cl %F% /c real.cpp /Fd:real.pdb /Fo:real_o\ && link /nologo /DEBUG /OPT:REF /OUT:real.exe real_o\real.obj gs_o\*.obj %L%)
if "%1"=="more" cl %F% more.cpp %R%\GameScripts\FlockingComponent.cpp /Fe:more.exe /link /DEBUG /OPT:REF %L%
