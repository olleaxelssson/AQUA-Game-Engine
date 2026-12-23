# Scripts load again while AQUA is open: a new one, a changed one that waits for Stop, and one with an error that keeps the last.
# The build itself is a stand-in that gives the next ready file. TestScripts.ps1 -Build runs the real one too.
param([switch]$Build)
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$studio=if($env:AQUA_EXE){$env:AQUA_EXE}else{"$EngineRoot/AQUA.exe"}
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Runtime","$root/Scripts","$root/GameScripts","$root/build" -ItemType Directory -Force | Out-Null
New-Item "$root/.studio-test" -ItemType File | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
foreach($n in 1,2){@"
#include <engine/component.hpp>
#include <engine/log.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    explicit Code(const Component&) {}
    void start() override { info("lifter", "Version $n runs on {}", world->object(self).name); }
    void update(float) override { world->move(self, {0, $n, 0}, {}); }
};
Script script({"Lifter", "Version $n", {}, ComponentType::Needs::Still, makeBehaviour<Code>});
}
"@ | Set-Content "$root/$n.cpp" -Encoding ascii}
$vars="${env:ProgramFiles(x86)}\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
$lib="$EngineRoot/build/cmake/bgfx/AQUA.lib"
@"
@echo off
cd /d "$root"
call "$vars" >nul || exit /b 1
for %%n in (1 2) do cl /nologo /LD /MD /O2 /EHsc /std:c++20 /DNDEBUG /I "$EngineRoot\Runtime\include" %%n.cpp /link "$lib" /OUT:%%n.dll || exit /b 1
"@ | Set-Content "$root/make.cmd" -Encoding ascii
cmd /c "$root\make.cmd" | Out-File "$root/make.log"
if($LASTEXITCODE){throw "The scripts do not compile, see $root/make.log"}
@"
@echo off
cd /d "%~dp0.."
if not exist 1.dll if not exist 2.dll (
  echo Lifter.cpp^(7^): error C2065: 'height': undeclared identifier
  exit /b 1
)
if exist 1.dll (move /y 1.dll build\GameScripts.dll) else (move /y 2.dll build\GameScripts.dll)
"@ | Set-Content "$root/Scripts/BuildScripts.cmd" -Encoding ascii
'spawn box','script Lifter','save' | Set-Content "$root/start.txt" -Encoding ascii
$wait='-|'*11+'-' # Hidden windows can draw some hundred frames each second.
$clicks="tools|scripts|build scripts|$wait|Play|$wait|build scripts|$wait|Play|$wait|Play|$wait|Play|build scripts|$wait|Play|$wait"
$p=Start-Process $studio -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --ui-test --run start.txt --clicks `"$clicks`" --screenshot scripts --screenshot-frame $(20+10*$clicks.Split('|').Count)"
$null=$p.Handle
if(!$p.WaitForExit(60000)){$p.Kill();throw 'AQUA did not finish'}
if($p.ExitCode){throw "AQUA ended with $($p.ExitCode)"}
$log=Get-Content "$root/Studio.log" -Raw
$found=@([regex]::Matches($log,"Version \d runs|Loaded \d+ scripts|error C2065: 'height'") | ForEach-Object Value)
$want='Loaded 1 scripts','Version 1 runs','Loaded 1 scripts','Version 2 runs',"error C2065: 'height'",'Version 2 runs'
if(($found -join '|') -ne ($want -join '|')){throw "Wrong order: $($found -join ' | ')"}
if(Get-ChildItem ([IO.Path]::GetTempPath()) -Filter "AQUA-scripts-$($p.Id)-*.dll"){throw 'AQUA left its copy of the scripts'}
# With Build when a file is saved, a new file and a changed file are enough. Other files and a file that stays the same are not.
Remove-Item "$root/Studio.log"
Set-Content "$root/Studio.scripts" '1' -Encoding ascii
Set-Content "$root/GameScripts/Old.cpp" '//' -Encoding ascii
cmd /c "$root\make.cmd" | Out-File "$root/make.log"
$p=Start-Process $studio -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList '--d3d11 --ui-test --run start.txt --screenshot saved --screenshot-frame 1000000'
$null=$p.Handle
function Wait-Loads($count,$seconds){
    $until=(Get-Date).AddSeconds($seconds)
    do{
        Start-Sleep -Milliseconds 100
        $now=[regex]::Matches((Get-Content "$root/Studio.log" -Raw -ErrorAction SilentlyContinue),'Loaded \d+ scripts').Count
    }while($now -lt $count -and !$p.HasExited -and (Get-Date) -lt $until)
    $now
}
try{
    if(Wait-Loads 1 3){throw 'AQUA built scripts that did not change'}
    Set-Content "$root/GameScripts/Notes.txt" 'x'
    if(Wait-Loads 1 2){throw 'AQUA built after a change of another file'}
    Copy-Item "$root/1.cpp" "$root/GameScripts/Lifter.cpp"
    if((Wait-Loads 1 10) -ne 1){throw 'AQUA did not build a new script'}
    Add-Content "$root/GameScripts/Lifter.cpp" '// Changed'
    if((Wait-Loads 2 10) -ne 2){throw 'AQUA did not build a changed script'}
    if((Wait-Loads 3 2) -ne 2){throw 'AQUA built one change more than once'}
}finally{
    if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
    Get-ChildItem ([IO.Path]::GetTempPath()) -Filter "AQUA-scripts-$($p.Id)-*.dll" | Remove-Item
}
if($Build){
    $file="$EngineRoot/GameScripts/ReloadCheck.cpp"
    try{
        (Get-Content "$root/2.cpp" -Raw).Replace('Lifter','ReloadCheck') | Set-Content $file -Encoding ascii
        cmd /c "$EngineRoot\Scripts\BuildScripts.cmd" | Out-File "$root/build.log"
        if($LASTEXITCODE){throw "The build failed, see $root/build.log"}
        foreach($made in 'build/GameScripts.dll','build/cmake/bgfx/Player.exe'){
            if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$EngineRoot/$made")).Contains('ReloadCheck')){throw "$made has no new script"}
        }
    }finally{
        Remove-Item $file
        cmd /c "$EngineRoot\Scripts\BuildScripts.cmd" | Out-File "$root/build-after.log"
    }
}
Write-Output 'Scripts loaded again while AQUA was open, also by themselves after a file was saved'
