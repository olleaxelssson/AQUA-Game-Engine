# Objects get other parents by dragging, with the menu and with commands. They stay where they are, also after undo, save and reload.
# AQUA and an exported game must show the same scene after the parents and children have moved.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
. "$PSScriptRoot/Picture.ps1"
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Game/Levels" -ItemType Directory -Force | Out-Null
# Name, model, position, rotation, scale, color, body, parent.
$objects=@(@('Ground','@box','0 -0.5 0','0 0 0','40 1 40','0.35 0.4 0.37',1,-1),@('Cup','@box','1 2.5 1','0 0.3 0','1 1 1','0.9 0.2 0.15',0,-1),
    @('Arm','@box','1.2 3.3 0.4','0 0.8 0','2.2 0.3 0.3','0.15 0.4 0.9',0,-1),@('Table','','0 0 0','0 0.5 0','1.5 1.5 1.5','1 1 1',0,-1),
    @('Top','@box','0 1 0','0 0 0','2 0.2 2','0.6 0.45 0.25',0,3),@('Player start','@box','0 0.1 -9','0 0 0','1 1 1','1 1 1',0,-1))
$rows=foreach($o in $objects){"`"$($o[0])`" `"$($o[1])`" `"`" $($o[2]) $($o[3]) $($o[4]) $($o[5]) 0 0.8 $($o[6]) 1 0.5 0.2 $(if($o[0] -eq 'Player start'){0}else{1}) 1 $($o[7]) `"`" `"`" `"`" `"`" 0 0 0 1 1 `"`" `"`" 0 65535 0"}
$start="LEVEL9 6 0.55 1 -0.4 3.4 60 1 0 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 `"`"`n$($rows -join "`n")`nASSETS 0`nCOMPONENTS 2`n1 Move 3 x 1 seconds 0.5 wait 1000`n3 Move 3 x -2.5 seconds 0.5 wait 1000`n"
[IO.File]::WriteAllText("$root/Game/Levels/Room.level",$start)
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Room`" `"Levels/Room.level`"`n")
function Start-Studio($run,$game,$commands,$shot,$more=''){
    New-Item "$root/$run/Runtime","$root/$run/build/cmake/bgfx","$root/$run/ThirdParty" -ItemType Directory | Out-Null
    Copy-Item "$game" "$root/$run/Game" -Recurse
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/$run/Runtime" -Recurse
    if($run -like 'export*'){
        Copy-Item "$EngineRoot/build/cmake/bgfx/Player.exe","$EngineRoot/build/cmake/bgfx/redist" "$root/$run/build/cmake/bgfx" -Recurse
        foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
            $to="$root/$run"+$license.FullName.Substring($EngineRoot.Length)
            New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
            Copy-Item $license.FullName $to
        }
    }
    New-Item "$root/$run/.studio-test" -ItemType File | Out-Null # Lets --ui-test move the mouse.
    Set-Content "$root/$run/commands.txt" $commands -Encoding ascii
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory "$root/$run" -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project Game/Game.aqua-proj --open Levels/Room.level --screenshot $run --screenshot-frame $shot --run ../commands.txt $more"
    $null=$p.Handle
    @{name=$run;process=$p}
}
function Wait-All($runs){
    foreach($r in $runs){if(!$r.process.WaitForExit(60000)){$runs | ForEach-Object {if(!$_.process.HasExited){$_.process.Kill()}};throw "$($r.name) did not finish"}}
    foreach($r in $runs){if($r.process.ExitCode){throw "$($r.name) failed"}}
}
# The parent of each object, by name.
function Read-Parents($file){
    $lines=@(Get-Content $file | Select-Object -Skip 1 -First 6)
    $names=@($lines | ForEach-Object {($_ -split '"')[1]})
    $of=@{}
    foreach($line in $lines){
        $values=(($line -split '"',7)[6]).Trim() -split ' '
        $of[($line -split '"')[1]]=if([int]$values[20] -lt 0){'none'}else{$names[[int]$values[20]]}
    }
    $of
}
function Assert-Parents($run,$cup,$arm){
    $of=Read-Parents "$root/$run/Game/Levels/Room.level"
    if($of['Cup'] -ne $cup -or $of['Arm'] -ne $arm -or $of['Top'] -ne 'Table'){throw "$run`: cup in $($of['Cup']), arm in $($of['Arm']), top in $($of['Top'])"}
}
$nest="select Cup`nparent Table`nselect Arm`nparent Cup`n"
Wait-All @((Start-Studio 'drag' "$root/Game" 'help' 240 '--ui-test --tree-check'),(Start-Studio 'commands' "$root/Game" "$nest`parent none`nundo`nundo`nredo`nselect Table`nparent Arm`nselect Ground`nparent Table`nsave" 40),
    (Start-Studio 'exportapart' "$root/Game" 'export "../out/Room" "Room"' 40),
    (Start-Studio 'child' "$root/Game" 'help' 70 '--ui-test --clicks "right:row:3|3D object|+ Box|Save"'))
Assert-Parents 'drag' 'Table' 'Cup'
Assert-Parents 'commands' 'Table' 'Cup'
# The menu of an object adds inside it: at its place, and 1 m wide although the table is 1.5 times as large.
if((Get-Content "$root/child/Game/Levels/Room.level" -Raw) -notmatch '(?m)^"Box" "@box" "" 0 0 0 0 0 0 0\.6666\d* 0\.6666\d* 0\.6666\d* .* 1 1 3 ""'){throw 'The menu of an object did not add a box inside it'}
$log=Get-Content "$root/commands/Studio.log" -Raw
if($log -notmatch 'cannot be inside itself: Table' -or $log -notmatch 'physics body cannot have a parent'){throw 'A wrong parent was not refused with a reason'}
# The scene that dragging made is opened again, played, and exported.
Wait-All @((Start-Studio 'before' "$root/Game" "goto 0 1.7 -9`nturn 0" 40),(Start-Studio 'after' "$root/drag/Game" "goto 0 1.7 -9`nturn 0" 40),
    (Start-Studio 'play' "$root/drag/Game" "goto 0 1.7 -9`nturn 0`nwalk" 200),(Start-Studio 'export' "$root/drag/Game" 'export "../out/Room" "Room"' 40))
function Start-Game($name,$from,$api){
    New-Item "$root/$name" -ItemType Directory | Out-Null
    $p=Start-Process "$root/$from/out/Room/Room.exe" "--$api --screenshot $name --screenshot-frame 200" -WorkingDirectory "$root/$name" -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name=$name;process=$p}
}
Wait-All @((Start-Game 'game-d3d11' 'export' 'd3d11'),(Start-Game 'game-vk' 'export' 'vk'),(Start-Game 'game-gl' 'export' 'gl'),(Start-Game 'apart' 'exportapart' 'd3d11'))
function Read-View($run){[Picture]::Middle("$root/$run/Game/$run.tga",232,112,763,328)} # The 3D view of AQUA.
$still=[Picture]::Differ((Read-View 'before'),(Read-View 'after'))
$game=[Picture]::Middle("$root/game-d3d11/game-d3d11.tga",0,0,0,0)
$play=[Picture]::Differ($game,(Read-View 'play'))
$apart=[Picture]::Differ($game,[Picture]::Middle("$root/apart/apart.tga",0,0,0,0))
$others=foreach($api in 'vk','gl'){[Picture]::Differ($game,[Picture]::Middle("$root/game-$api/game-$api.tga",0,0,0,0))}
$numbers='unchanged by new parents {0:n2}, AQUA and game {1:n2}, Vulkan {2:n2}, OpenGL {3:n2}, without parents {4:n2}' -f $still,$play,$others[0],$others[1],$apart
if($still -gt .5 -or $play*2 -gt $apart -or ($others | Measure-Object -Maximum).Maximum -gt .5){throw "The pictures do not agree: $numbers"}
"Parents by dragging, menu and commands, a new child, undo, reload, play and export passed. Differences, 0 to 255: $numbers"
