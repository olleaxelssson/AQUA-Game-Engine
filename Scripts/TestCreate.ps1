# Makes things as a creator does, with the mouse: spawns shapes, drops scripts on them, records an animation and draws a picture.
# Then an exported game must show the same scene on each graphics API, and the eleven shapes must all load.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
. "$PSScriptRoot/Picture.ps1"
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Game/Levels" -ItemType Directory -Force | Out-Null
$ground='"Ground" "@box" "" 0 -0.5 0 0 0 0 40 1 40 0.35 0.4 0.37 0 0.8 1 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0'
$start='"Player start" "@box" "" 1.3 0.1 -6 0 0 0 1 1 1 1 1 1 0 0.8 0 1 0.5 0.2 0 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0'
[IO.File]::WriteAllText("$root/Game/Levels/Room.level","LEVEL9 2 0.55 1 -0.4 3.4 60 1 0 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 `"`"`n$ground`n$start`nASSETS 0`n")
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Room`" `"Levels/Room.level`"`n")
function Start-Studio($run,$game,$commands,$shot,$more=''){
    New-Item "$root/$run/Runtime","$root/$run/build/cmake/bgfx","$root/$run/ThirdParty" -ItemType Directory | Out-Null
    Copy-Item "$game" "$root/$run/Game" -Recurse
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/$run/Runtime" -Recurse
    Copy-Item "$EngineRoot/GameScripts" "$root/$run" -Recurse
    if($run -eq 'export'){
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
$shapes='box','sphere','bean','cylinder','cone','pyramid','ramp','ring','circle','square','sheet'
Wait-All @(Start-Studio 'make' "$root/Game" 'help' 420 '--ui-test --create-check')
$level=Get-Content "$root/make/Game/Levels/Room.level" -Raw
foreach($part in '"Bean" "@bean"','"Ring" "@ring"','"Picture" "../Pictures/Picture.png"','(?m)^2 AimAssistComponent ','(?m)^3 AuraComponent ','(?m)^2 Animator ','"../Animations/Bean\.anim"'){
    if($level -notmatch $part){throw "The level has no $part"}
}
# Recording made a key at one second that moves the bean, and left the bean itself in its place.
$keys=@(Get-Content "$root/make/Game/Animations/Bean.anim" | Where-Object {$_ -match '^key '})
if($keys.Count -ne 2 -or $keys[1] -notmatch '^key 1 move (\S+) (\S+) (\S+) ' -or [Math]::Abs([float]$Matches[1])+[Math]::Abs([float]$Matches[2])+[Math]::Abs([float]$Matches[3]) -lt .1){throw "Wrong keys: $keys"}
# An object below the animated one gets its keys in the same file.
New-Item "$root/Group/Levels" -ItemType Directory -Force | Out-Null
Copy-Item "$root/Game/Levels/Room.level" "$root/Group/Levels"
Copy-Item "$root/Game/Game.aqua-proj" "$root/Group"
$clicks='tools|animator|animate object|-|-|-|-|-|anim ruler|anim add|-|-|-|-'
Set-Content "$root/pick.txt" 'select Sphere' -Encoding ascii
Wait-All @(Start-Studio 'both' "$root/Group" @('goto 0 1 0','spawn box','spawn sphere','parent Box','select Box') 200 "--ui-test --clicks `"$clicks`" --then 80 ../../pick.txt")
$text=Get-Content "$root/both/Game/Animations/Box.anim"
if("$($text | ForEach-Object {($_ -split ' ')[0..1] -join ' '})" -notmatch '^length 2 key 0 object Sphere key 0 key [\d.]+$'){throw "Wrong group animation: $text"}
# The makers write a sound, a material with three pictures and a model, and the first two go on the selected object.
New-Item "$root/Maker/Levels" -ItemType Directory -Force | Out-Null
Copy-Item "$root/Game/Levels/Room.level" "$root/Maker/Levels"
Copy-Item "$root/Game/Game.aqua-proj" "$root/Maker"
$clicks='tools|sound maker|-|sound Laser|-|sound use|-|tools|sound maker|-|tools|texture maker|-|-|texture use|-|-|Save|-|-'
Wait-All @(Start-Studio 'makers' "$root/Maker" @('goto 0 1 0','spawn box','glb Box.glb') 260 "--ui-test --clicks `"$clicks`"")
$made=Get-ChildItem "$root/makers" -Recurse -Include 'Laser.wav','Bricks.material','Bricks.png','Bricks normal.png','Bricks surface.png','Box.glb'
if(@($made).Count -ne 6 -or @($made | Where-Object {$_.Length -lt 100})){throw "The makers wrote only $($made.Name)"}
$text=Get-Content "$root/makers/Game/Levels/Room.level" -Raw
if($text -notmatch 'Laser\.wav' -or $text -notmatch 'Bricks normal\.png'){throw 'The box does not use what was made'}
# Both open again with their sliders. A change goes over the same file, and the box keeps it.
New-Item "$root/Opened" -ItemType Directory | Out-Null
Copy-Item "$root/makers/Game/*" "$root/Opened" -Recurse
$laser=(Get-Item "$root/Opened/*/Laser.wav").FullName;$sound="Game/"+(Split-Path (Split-Path $laser) -Leaf)+'/Laser.wav'
Wait-All @((Start-Studio 'again' "$root/Opened" @("maker $($sound.Substring(5))",'maker Materials/Bricks.material') 170 '--ui-test --clicks "-|-|texture other|-|texture over|-|sound over|-|-"'),
# A person plays, and AQUA plays the same again. After a wall is in the way, it says so.
           (Start-Studio 'record' "$root/Game" 'goto 0 0 0' 200 '--ui-test --clicks "developer|recorded play|-|playtest record|-|key:W|key:W|key:D|-|-|playtest stop|-|playtest check|-|-"'))
foreach($made in 'Audio/Laser.wav.meta','Materials/Bricks.material.meta'){if((Get-Content "$root/again/Game/$made" -Raw) -notmatch '(?m)^ASSET1 \S+\r?\nRECIPE '){throw "$made has no recipe"}}
if((Get-FileHash "$root/again/Game/Audio/Laser.wav").Hash -ne (Get-FileHash $laser).Hash){throw 'The same sliders gave another sound'}
if((Get-Content "$root/again/Game/Materials/Bricks.material.meta" -Raw) -eq (Get-Content "$root/makers/Game/Materials/Bricks.material.meta" -Raw)){throw 'The material did not change'}
if((Get-Content "$root/record/Studio.log" -Raw) -notmatch 'Recorded play Play: the same'){throw 'The recording does not go the same way'}
New-Item "$root/Blocked" -ItemType Directory | Out-Null
Copy-Item "$root/record/Game/*" "$root/Blocked" -Recurse
$path="$root/Blocked/Levels/Room.level"
$text=[IO.File]::ReadAllText($path) -replace '^LEVEL9 2 ','LEVEL9 3 ' -replace '(?m)^ASSETS 0',($ground.Replace('"Ground"','"Wall"').Replace('0 -0.5 0 0 0 0 40 1 40','0 1 0 0 0 0 40 4 40')+"`nASSETS 0")
[IO.File]::WriteAllText($path,$text)
Wait-All @(Start-Studio 'walled' "$root/Blocked" 'playtest check Play' 60)
if((Get-Content "$root/walled/Studio.log" -Raw) -notmatch 'Recorded play Play: After [\d.]+ s the player is'){throw 'The wall in the way was not noticed'}
# The mouse draws a curve between two keys, and then the brush puts stones on a box, on the ground and nowhere else.
New-Item "$root/Stones/Levels" -ItemType Directory -Force | Out-Null
Copy-Item "$root/Game/Levels/Room.level" "$root/Stones/Levels"
Copy-Item "$root/Game/Game.aqua-proj" "$root/Stones"
$clicks='tools|animator|animate object|-|-|-|-|-|anim ruler|anim add|-|anim key 0|-|anim way|anim way 7|-|-|slide:anim handle 1|-|-|-'
Wait-All @((Start-Studio 'curve' "$root/Stones" @('goto 0 1 0','spawn box') 260 "--ui-test --clicks `"$clicks`""),
           (Start-Studio 'brush' "$root/Stones" @('goto 0 .5 0','spawn box','goto 8 1 8','spawn sphere','place Sphere 0 1 0 0.4 5','place Sphere 0 1 0 6 60','select Box') 160 '--ui-test --clicks "tools|place objects|-|-|-|slide:view|-|-|Save|-|-"'))
$text=Get-Content "$root/curve/Game/Animations/Box.anim" -Raw
if($text -notmatch 'key 0 .* curve (\S+) (\S+) 0\.2 1\s' -or $Matches[1] -eq '0.4'){throw "The mouse did not change the curve: $text"}
$placed=@(Get-Content "$root/brush/Game/Levels/Room.level" | Where-Object {$_ -match '^"Sphere copy"'} | ForEach-Object {[float]($_ -split '"')[6].Trim().Split(' ')[1]})
$command=[int]((Get-Content "$root/brush/Studio.log" -Raw) -replace '(?s)^.*Placed (\d+).*$','$1')
if($command -lt 3 -or $placed.Count -le $command){throw "Placed: $command with the command, $($placed.Count) at the end"}
if(!($placed | Where-Object {$_ -gt 1.2}) -or !($placed | Where-Object {$_ -lt .8})){throw "The copies are not on the box and on the ground: $placed"}
# A red line from the middle to a corner. The fill was undone.
Add-Type -AssemblyName System.Drawing
$picture=[Drawing.Bitmap]::new("$root/make/Game/Pictures/Picture.png")
$red=0;$other=0
foreach($y in 0..($picture.Height-1)){foreach($x in 0..($picture.Width-1)){$c=$picture.GetPixel($x,$y);if($c.A){if($c.R -gt 200 -and $c.G -lt 120){$red++}else{$other++}}}}
$size=$picture.Width
$cleared=$picture.GetPixel($size/2,$size/2).A -eq 0
$picture.Dispose()
if($size -ne 16 -or !$cleared -or $red -lt 3 -or $red -gt 12 -or $other){throw "Wrong picture: $size wide, $red red, $other other pixels"}
$x=-5.2
$row=foreach($shape in $shapes){"goto $x 1 3";"spawn $shape";$x+=1.3} # Behind what was made.
Wait-All @(Start-Studio 'export' "$root/make/Game" (@($row)+'save','export "../out/Room" "Room"') 40)
$names=Get-Content "$root/export/Game/Levels/Room.level" | Select-Object -Skip 6 -First $shapes.Count | ForEach-Object {($_ -split '"')[1].ToLower()}
if("$names" -ne "$shapes"){throw "Wrong shapes: $names"}
$games=foreach($run in 'd3d11 100','vk 100','gl 100','d3d11 160'){
    $api,$frame=$run -split ' '
    $name="game-$api-$frame"
    New-Item "$root/$name" -ItemType Directory | Out-Null
    $p=Start-Process "$root/export/out/Room/Room.exe" "--$api --screenshot $name --screenshot-frame $frame" -WorkingDirectory "$root/$name" -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name=$name;process=$p}
}
Wait-All $games
$views=foreach($g in $games){,[Picture]::Middle("$root/$($g.name)/$($g.name).tga",0,0,0,0)}
$moved=[Picture]::Differ($views[0],$views[3])
if($moved -lt .1){throw "Nothing moves in the game: $moved"}
$others=[Picture]::Differ($views[0],$views[1]),[Picture]::Differ($views[0],$views[2])
if(($others | Measure-Object -Maximum).Maximum -gt .5){throw "The games do not agree: $others"}
'Eleven shapes, scripts by dragging, a recorded animation, pixel art and the exported game passed. Differences, 0 to 255: Vulkan {0:n2}, OpenGL {1:n2}, later {2:n2}' -f $others[0],$others[1],$moved
