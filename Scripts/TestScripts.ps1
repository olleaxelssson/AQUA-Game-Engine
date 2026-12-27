# Scripts load again while AQUA is open: a new one, a changed one while the game plays and goes on where it was, and one with an error that keeps the last.
# Then the Script collector. The build itself is a stand-in that gives the next ready file. TestScripts.ps1 -Build runs the real one too.
param([switch]$Build)
. "$PSScriptRoot/Testing.ps1"
New-Home $root
New-Item "$root/Scripts","$root/GameScripts","$root/build","$root/ready" -ItemType Directory | Out-Null
$log="$root/Studio.log"
foreach($n in 1,2){
$more=@('','v("heat", heat), ')[$n-1] # A build with one variable more. The others must stay.
@"
#include <engine/component.hpp>
#include <engine/log.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed = 2, heat = 1, fuel = 5;
    Color glow{0xff8000};
    std::string title = "Hello", target;
    int way = 1;
    void inspect(Values& v) override {
        v("speed", speed, 0, 10, "Meters per second"), v("way", way, 0, 2, "Which way", "Left\0Right\0Up\0");
        v("glow", glow, "Its color"), v("title", title, "What it says"), v.object("target", target, "Where it goes");
        $more v("fuel", fuel);
    }
    void start() override { info("lifter", "Version $n runs on {}", world->object(self).name); }
    bool first = true;
    void update(float) override {
        if (std::exchange(first, false))
            info("lifter", "Version $n finds {:.0f} fuel {:g}", world->position(self).x, std::exchange(fuel, 42.f));
        world->move(self, {$($n*10), 0, 0}, {});
    }
};
Script script(scriptOf<Code>("Lifter", "Version $n", ComponentType::Needs::Still));
}
"@ | Set-Content "$root/$n.cpp" -Encoding ascii
    Build-Scripts "$root/ready/$n.dll" "$root/$n.cpp"
}
@"
@echo off
cd /d "%~dp0.."
if not exist 1.dll if not exist 2.dll (
  echo Lifter.cpp^(7^): error C2065: 'height': undeclared identifier
  exit /b 1
)
if exist 1.dll (move /y 1.dll build\GameScripts.dll) else (move /y 2.dll build\GameScripts.dll)
"@ | Set-Content "$root/Scripts/BuildScripts.cmd" -Encoding ascii
$lifter='spawn box','script Lifter','save'
$wait='-|'*11+'-' # Hidden windows can draw some hundred frames each second.
Copy-Item "$root/ready/*.dll" $root
$run=Start-Aqua scripts -Commands $lifter -Clicks "tools|scripts|build scripts|$wait|Play|$wait|build scripts|$wait|Play|$wait|Play|$wait|Play|build scripts|$wait|Play|$wait"
Wait-Runs $run
$found=@([regex]::Matches((Read-Text $log),"Version \d runs|Version \d finds -?\d+ fuel \d+|Loaded \d+ scripts|error C2065: 'height'") | ForEach-Object Value)
$want='Loaded 1 scripts','Version 1 runs','Version 1 finds 0 fuel 5','Version 2 runs','Loaded 1 scripts','Version 2 finds 10 fuel 42','Version 2 runs','Version 2 finds 0 fuel 5',"error C2065: 'height'",'Version 2 runs','Version 2 finds 0 fuel 5'
if(($found -join '|') -ne ($want -join '|')){throw "Wrong order: $($found -join ' | ')"}
$temp=[IO.Path]::GetTempPath()
if(Get-ChildItem $temp -Filter "AQUA-scripts-$($run.process.Id)-*.dll"){throw 'AQUA left its copy of the scripts'}
# The variables of a script are fields before play, and values that change during play.
Copy-Item "$root/ready/2.dll" "$root/build/GameScripts.dll" -Force
Invoke-Aqua values -Commands 'spawn box','component Lifter speed 4 title Bye','play','step 2','values','values speed 99','values glow 0 1 0','values title Again','values way 2' -Frame 60
$said=Read-Text $log
foreach($line in 'Lifter speed = 4','Lifter title = Bye','Lifter fuel = 42','Lifter speed = 10','Lifter glow = 0 1 0','Lifter title = Again','Lifter way = 2'){
    if(!$said.Contains($line)){throw "The console does not say: $line"}
}
# With Build when a file is saved, a new file and a changed file are enough. Other files and a file that stays the same are not.
Remove-Item $log
Set-Content "$root/Studio.scripts" '1' -Encoding ascii
Set-Content "$root/GameScripts/Old.cpp" '//' -Encoding ascii
Copy-Item "$root/ready/*.dll" $root
$p=(Start-Aqua saved '--ui-test' -Commands $lifter -Frame 1000000).process
function Wait-Loads($count,$seconds){
    $until=(Get-Date).AddSeconds($seconds)
    do{
        Start-Sleep -Milliseconds 100
        $now=[regex]::Matches((Get-Content $log -Raw -ErrorAction SilentlyContinue),'Loaded \d+ scripts').Count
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
    Get-ChildItem $temp -Filter "AQUA-scripts-$($p.Id)-*.dll" | Remove-Item
}
# Script collector: + copies a script into GameScripts and adds it to the selected object. Saving puts the changed file in a category
# of your own in place of the old one, and Remove leaves the one in GameScripts.
$mine="$root/GameScripts/Lifted.cpp"
$collected="$root/ScriptCollector/Motion/Lifted.cpp"
$kept="$root/ScriptCollector/My scripts/Lifted.cpp"
New-Item (Split-Path $collected) -ItemType Directory | Out-Null
(Read-Text "$root/1.cpp").Replace('Lifter','Lifted') | Set-Content $collected -Encoding ascii
Remove-Item "$root/Studio.scripts","$root/GameScripts/Old.cpp"
function Use-Collector($clicks){
    $frames=20+10*$clicks.Split('|').Count
    Invoke-Aqua collector -Commands 'spawn box' -Clicks $clicks -Then $frames,'save' -Frame ($frames+30)
}
$open='tools|script collector|category:Motion|use:Lifted'
Use-Collector $open
if(!(Test-Path $mine)){throw 'The script did not go to GameScripts'}
Assert-File "$root/Studio.level" 'Lifted'
Add-Content $mine '// Mine'
Use-Collector "$open|save script|script to save|save:Lifted|save to collector"
Assert-File $mine 'Mine' # The collector does not write over a script of the game.
Assert-File $kept 'Mine'
if(Test-Path $collected){throw 'The collector has the script twice'}
Use-Collector 'tools|script collector|category:My scripts|right:script:Lifted|remove collected'
if(Test-Path $kept){throw 'The script was not removed'}
if(!(Test-Path $mine)){throw 'Remove took the script out of the game'}
if($Build){
    $file="$EngineRoot/GameScripts/ReloadCheck.cpp"
    try{
        (Read-Text "$root/2.cpp").Replace('Lifter','ReloadCheck') | Set-Content $file -Encoding ascii
        cmd /c "$PSScriptRoot\BuildScripts.cmd" | Out-File "$root/build.log"
        if($LASTEXITCODE){throw "The build failed, see $root/build.log"}
        foreach($made in 'build/GameScripts.dll','build/cmake/bgfx/Player.exe'){
            if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$EngineRoot/$made")).Contains('ReloadCheck')){throw "$made has no new script"}
        }
    }finally{
        Remove-Item $file
        cmd /c "$PSScriptRoot\BuildScripts.cmd" | Out-File "$root/build-after.log"
    }
}
'Scripts loaded again while AQUA was open, also by themselves after a file was saved. The collector gave, saved and removed one'
