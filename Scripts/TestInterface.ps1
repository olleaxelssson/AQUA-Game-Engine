# Uses the editor window as a person does: renames in the list, selects with a box, walks through the history, changes a key,
# keeps a workspace, marks a folder, finds a setting and an object, and adds the ready-made game screens.
param([switch]$Keep) # Leaves the pictures.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Game/Levels" -ItemType Directory -Force | Out-Null
$ground='"Ground" "@box" "" 0 -0.5 0 0 0 0 40 1 40 0.35 0.4 0.37 0 0.8 1 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0'
[IO.File]::WriteAllText("$root/Game/Levels/Room.level","LEVEL9 1 0.55 1 -0.4 3.4 60 1 0 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 `"`"`n$ground`nASSETS 0`n")
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Room`" `"Levels/Room.level`"`n")
function Start-Studio($run,$commands,$clicks){
    New-Item "$root/$run/Runtime","$root/$run/build/cmake/bgfx","$root/$run/ThirdParty" -ItemType Directory | Out-Null
    Copy-Item "$root/Game" "$root/$run/Game" -Recurse
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/$run/Runtime" -Recurse
    New-Item "$root/$run/Docs" -ItemType Directory | Out-Null
    Copy-Item "$EngineRoot/Docs/*.md" "$root/$run/Docs"
    New-Item "$root/$run/.studio-test" -ItemType File | Out-Null
    Set-Content "$root/$run/commands.txt" $commands -Encoding ascii
    $frames=30+10*($clicks -split '\|').Count
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory "$root/$run" -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project Game/Game.aqua-proj --open Levels/Room.level --screenshot $run --screenshot-frame $frames --run ../commands.txt --ui-test --clicks `"$clicks`""
    $null=$p.Handle
    @{name=$run;process=$p}
}
function Wait-All($runs){
    foreach($r in $runs){if(!$r.process.WaitForExit(60000)){$runs | ForEach-Object {if(!$_.process.HasExited){$_.process.Kill()}};throw "$($r.name) did not finish"}}
    foreach($r in $runs){if($r.process.ExitCode){throw "$($r.name) failed: $(Get-Content "$root/$($r.name)/Studio.log" -Tail 3)"}}
}
function Objects($run){Get-Content "$root/$run/Game/Levels/Room.level" | Where-Object {$_ -match '^"[^"]*" "(@|")'} | ForEach-Object {($_ -split '"')[1]}}
$three='goto 0 .5 0','spawn box','goto 2 .5 0','spawn sphere','goto -2 .5 0','spawn cone'
$screens='Main menu','Pause menu','Settings screen','Health and score','You win'
$add=($screens | Where-Object {$_ -ne 'Settings screen'} | ForEach-Object {"right:below the rows|Game screen|+ $_|-"}) -join '|'
Wait-All @((Start-Studio 'rename' $three 'right:row:1|rename object|-|type:Crate|row:2|Save|-|-'),
           (Start-Studio 'box' ($three+'select Ground') 'box:330,150,960,520|-|key:shift+H|-|key:shift+H|key:ctrl+G|-|Save|-|-'),
           (Start-Studio 'history' $three 'window|open history|-|-|step 2|-|step 0|step 1|-|Save|-|-'),
           (Start-Studio 'screens' @('goto 0 1 0') "$add|Save|-|-"))
Wait-All @((Start-Studio 'keys' ($three+'theme 3','accent 2') 'window|open keys|-|key focus|key:shift+G|-|key clone|key:shift+G|-|-|window|workspace name|type:Mine|-|-'),
           (Start-Studio 'find' ($three+'view_cube 1','notices 1') 'commands|-|type:cone|-|find setting|type:friction|-|favorites|mark folder|-|cube +X|-|-|-|Save|-|-'),
           (Start-Studio 'menu' ($three+'theme 3') 'right:view|-|view Clone|-|right:view|-|+ Group|-|Save|-|-'),
           (Start-Studio 'shape' ($three+'screen_shape 6','theme 1','accent 4','log hello','log hello') 'right:row:1|show only|-|log search|type:hello|-|-'))
if("$(Objects 'rename')" -ne 'Ground Crate Sphere Cone'){throw "Renamed: $(Objects 'rename')"}
if("$(Objects 'box')" -notmatch 'Group' -or "$(Objects 'box')" -notmatch 'Box Sphere Cone'){throw "In the box: $(Objects 'box')"}
$grouped=@(Get-Content "$root/box/Game/Levels/Room.level" | Where-Object {$_ -match '^"(Box|Sphere|Cone)" ' -and ($_ -split '"')[6].Trim().Split(' ')[20] -ne '-1'}).Count
if($grouped -ne 3){throw "$grouped of the 3 objects are in the group"}
$beside=@(Objects 'menu')
if($beside[-1] -ne 'Group' -or $beside.Count -ne 6){throw "The menu of the view made: $beside"}
if("$(Objects 'history')" -ne 'Ground Box'){throw "After the history: $(Objects 'history')"}
foreach($name in $screens){if((Objects 'screens') -notcontains $name){throw "No $name"}}
if(@((Objects 'screens') | Where-Object {$_ -eq 'Settings screen'}).Count -ne 1){throw 'The menus do not share the settings'}
$keys=Get-Content "$root/keys/Studio.keys"
if("$keys" -ne 'focus none clone Shift+G'){throw "Keys: $keys"}
if((Get-Content "$root/keys/Studio.workspaces/Mine.ini" -Raw) -notmatch '^tools[^\n]*\n\s*\['){throw 'The workspace is empty'}
$found=Get-Content "$root/find/Studio.log" -Raw
if($found -match '\berror\b'){throw $found}
if($Keep){Get-ChildItem $root -Recurse -Filter '*.tga' | ForEach-Object {$_.FullName}}
'Names, the box, the history, keys, a workspace, the search and five game screens passed'
if(!$Keep){Remove-Item $root -Recurse -Force}
