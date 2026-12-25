# Uses the Brain window as a person does: adds a character with a ready-made brain, adds parts to it, changes, moves, removes
# and takes back, and gives a second object the same file. Then it plays, and the example level shows what characters know.
param([switch]$Keep) # Leaves the pictures.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Game/Levels" -ItemType Directory -Force | Out-Null
$ground='"Ground" "@box" "" 0 -0.5 0 0 0 0 40 1 40 0.35 0.4 0.37 0 0.8 1 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0'
[IO.File]::WriteAllText("$root/Game/Levels/Room.level","LEVEL9 1 0.55 1 -0.4 3.4 60 1 0 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 `"`"`n$ground`nASSETS 0`n")
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Room`" `"Levels/Room.level`"`n")
Copy-Item "$EngineRoot/Projects/Examples" "$root/Examples" -Recurse
function Start-Studio($run,$project,$level,$commands,$clicks){
    New-Item "$root/$run/Runtime" -ItemType Directory | Out-Null
    Copy-Item "$root/$project" "$root/$run/$project" -Recurse
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/$run/Runtime" -Recurse
    New-Item "$root/$run/.studio-test" -ItemType File | Out-Null
    Set-Content "$root/$run/commands.txt" $commands -Encoding ascii
    $frames=30+10*($clicks -split '\|').Count
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory "$root/$run" -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project $project/$((Get-Item "$root/$project/*.aqua-proj").Name) --open Levels/$level.level --screenshot $run --screenshot-frame $frames --run ../commands.txt --ui-test --clicks `"$clicks`""
    $null=$p.Handle
    @{name=$run;process=$p}
}
$runs=(Start-Studio 'make' 'Game' 'Room' @('goto 0 0 0') 'right:below the rows|Character with a brain|+ Guard|-|part 0|+ part|+ part steps|-|+ part|+ part say|-|part text|type:Hello|-|+ part|+ part wait|-|part earlier|-|Save|-|-'),
      (Start-Studio 'edit' 'Game' 'Room' @('spawn bean','body static','brain Animal') 'part 1|part delete|-|brain undo|-|part 1|part later|-|part 1|part delete|-|Save|-|-'),
      (Start-Studio 'live' 'Examples' 'Minds' @('select "Wolf 1"','workspace Normal','minds 1','goto 4 0 6','play','step 420') 'commands|type:Brain|-|brain show all|-|-'),
      (Start-Studio 'fight' 'Examples' 'Minds' @('select "Red 1"','minds 1','goto 0 0 0','play','step 150') '-|-')
foreach($r in $runs){if(!$r.process.WaitForExit(60000)){$runs | ForEach-Object {if(!$_.process.HasExited){$_.process.Kill()}};throw "$($r.name) did not finish"}}
foreach($r in $runs){
    if($r.process.ExitCode){throw "$($r.name) failed: $(Get-Content "$root/$($r.name)/Studio.log" -Tail 3)"}
    if((Get-Content "$root/$($r.name)/Studio.log" -Raw) -match '\berror\b.*'){throw "$($r.name): $($Matches[0])"}
}
if($Keep){Get-ChildItem $root -Recurse -Filter '*.tga' | ForEach-Object {$_.FullName}}
$made=[IO.File]::ReadAllText((Get-Item "$root/make/Game/Brains/Guard.brain").FullName)
if($made -notmatch '(?s)  steps ""\n    wait ""\n    say "Hello"\n$'){throw "The new brain is: $made"}
$level=Get-Content "$root/make/Game/Levels/Room.level" -Raw
foreach($part in 'Team','Senses','Brain','HealthComponent'){if($level -notmatch "(?m)^1 $part "){throw "The character has no $part"}}
$cut=[IO.File]::ReadAllText((Get-Item "$root/edit/Game/Brains/Animal.brain").FullName)
if([regex]::Matches($cut,'(?m)^  if ').Count -ne 1 -or $cut -notmatch 'distance 20'){throw "After a removal, undo, a shift and a removal: $cut"}
'A new character, the parts of its brain, undo, and two pictures of play passed'
if(!$Keep){Remove-Item $root -Recurse -Force}
