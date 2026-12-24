# Scripts load again while AQUA is open: a new one, a changed one while the game plays and goes on where it was, and one with an error that keeps the last.
# Then the Script collector. The build itself is a stand-in that gives the next ready file. TestScripts.ps1 -Build runs the real one too.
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
    bool first = true;
    void update(float) override {
        if (std::exchange(first, false))
            info("lifter", "Version $n finds {:.0f}", world->position(self).x);
        world->move(self, {$($n*10), 0, 0}, {});
    }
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
$found=@([regex]::Matches($log,"Version \d runs|Version \d finds -?\d+|Loaded \d+ scripts|error C2065: 'height'") | ForEach-Object Value)
$want='Loaded 1 scripts','Version 1 runs','Version 1 finds 0','Version 2 runs','Loaded 1 scripts','Version 2 finds 10','Version 2 runs','Version 2 finds 0',"error C2065: 'height'",'Version 2 runs','Version 2 finds 0'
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
# Script collector: + copies a script into GameScripts and adds it to the selected object. Saving puts the changed file in a category
# of your own in place of the old one, and Remove leaves the one in GameScripts.
New-Item "$root/ScriptCollector/Motion" -ItemType Directory | Out-Null
(Get-Content "$root/1.cpp" -Raw).Replace('Lifter','Lifted') | Set-Content "$root/ScriptCollector/Motion/Lifted.cpp" -Encoding ascii
Remove-Item "$root/Studio.scripts","$root/GameScripts/Old.cpp"
function Use-Collector($clicks){
    'spawn box' | Set-Content "$root/start.txt" -Encoding ascii
    'save' | Set-Content "$root/then.txt" -Encoding ascii
    $frames=20+10*$clicks.Split('|').Count
    $p=Start-Process $studio -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --ui-test --run start.txt --then $frames then.txt --clicks `"$clicks`" --screenshot collector --screenshot-frame $($frames+30)"
    $null=$p.Handle
    if(!$p.WaitForExit(60000)){$p.Kill();throw 'AQUA did not finish with the collector'}
    if($p.ExitCode){throw "AQUA ended with $($p.ExitCode) in the collector"}
}
$open='tools|script collector|category:Motion'
Use-Collector "$open|use:Lifted"
if(!(Test-Path "$root/GameScripts/Lifted.cpp")){throw 'The script did not go to GameScripts'}
if(!(Get-ChildItem $root -Filter *.level -Recurse | Select-String -Quiet 'Lifted')){throw 'The object did not get the script'}
Add-Content "$root/GameScripts/Lifted.cpp" '// Mine'
Use-Collector "$open|use:Lifted|save script|script to save|save:Lifted|save to collector"
if(!(Select-String -Quiet 'Mine' "$root/GameScripts/Lifted.cpp")){throw 'The collector wrote over a script of the game'}
if(!(Select-String -Quiet 'Mine' "$root/ScriptCollector/My scripts/Lifted.cpp")){throw 'The script was not saved'}
if(Test-Path "$root/ScriptCollector/Motion/Lifted.cpp"){throw 'The collector has the script twice'}
Use-Collector 'tools|script collector|category:My scripts|right:script:Lifted|remove collected'
if(Test-Path "$root/ScriptCollector/My scripts/Lifted.cpp"){throw 'The script was not removed'}
if(!(Test-Path "$root/GameScripts/Lifted.cpp")){throw 'Remove took the script out of the game'}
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
Write-Output 'Scripts loaded again while AQUA was open, also by themselves after a file was saved. The collector gave, saved and removed one'
