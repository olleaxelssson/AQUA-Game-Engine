# Makes things as a creator does, with the mouse: spawns shapes, drops scripts on them, records an animation and draws a picture.
# Then an exported game must show the same scene on each graphics API, and the eleven shapes must all load.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
$rows=(Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '1.3 0.1 -6' -Visible 0)
Write-Game $game $rows
New-Home "$root/make"
Copy-Item "$EngineRoot/GameScripts" "$root/make" -Recurse
Invoke-Aqua make '--ui-test --create-check' -Frame 420 -Game $game
Assert-File "$root/make/Game/Levels/Room.level" '"Bean" "@bean"','"Ring" "@ring"','"Picture" "\.\./Pictures/Picture\.png"','^2 AimAssistComponent ','^3 AuraComponent ','^2 Animator ','"\.\./Animations/Bean\.anim"'
# Recording made a key at one second that moves the bean, and left the bean itself in its place.
$keys=@(Get-Content "$root/make/Game/Animations/Bean.anim" | Where-Object {$_ -match '^key '})
if($keys.Count -ne 2 -or $keys[1] -notmatch '^key 1 move (\S+) (\S+) (\S+) ' -or [Math]::Abs([float]$Matches[1])+[Math]::Abs([float]$Matches[2])+[Math]::Abs([float]$Matches[3]) -lt .1){throw "Wrong keys: $keys"}
# An object below the animated one gets its keys in the same file. The makers write a sound, a material with three pictures and
# a model, and the first two go on the selected object.
$animate='tools|animator|animate object|-|-|-|-|-|anim ruler|anim add|-'
Wait-Runs @((Start-Aqua both -Game $game -Commands 'goto 0 1 0','spawn box','spawn sphere','parent Box','select Box' -Clicks "$animate|-|-|-" -Then 80,'select Sphere'),
    (Start-Aqua makers -Game $game -Commands 'goto 0 1 0','spawn box','glb Box.glb' -Clicks 'tools|sound maker|-|sound Laser|-|sound use|-|sound nature|-|nature Footstep wood|-|sound like|-|sound save|-|tools|sound maker|-|tools|texture maker|-|-|texture use|-|-|Save|-|-'))
Assert-File "$root/both/Game/Animations/Box.anim" '\Alength 2\nkey 0 .*\nobject Sphere.*\nkey 0 .*\nkey [\d.]+ .*\n\z'
$made=@(Get-ChildItem "$root/makers/Game" -Recurse -Include 'Laser.wav','Bricks.material','Bricks.png','Bricks normal.png','Bricks surface.png','Box.glb')
if($made.Count -ne 6 -or ($made | Where-Object {$_.Length -lt 100})){throw "The makers wrote only $($made.Name)"}
Assert-File "$root/makers/Game/Audio/Footstep wood.wav.meta" '^RECIPE nature 4 1'
Assert-File "$root/makers/Game/Levels/Room.level" 'Laser\.wav','Bricks normal\.png'
# Both open again with their sliders. A change goes over the same file, and the box keeps it.
Wait-Runs @((Start-Aqua again -Game "$root/makers/Game" -Commands 'maker Audio/Laser.wav','maker Materials/Bricks.material' -Clicks '-|-|texture other|-|texture over|-|sound over|-|-'),
# A person plays, and AQUA plays the same again. After a wall is in the way, it says so.
    (Start-Aqua record -Game $game -Commands 'goto 0 0 0' -Clicks 'developer|recorded play|-|playtest record|-|key:W|key:W|key:D|-|-|playtest stop|-|playtest check|-|-'))
$again,$first=foreach($run in 'again','makers'){@{sound=(Get-FileHash "$root/$run/Game/Audio/Laser.wav").Hash;material=Read-Text "$root/$run/Game/Materials/Bricks.material.meta"}}
foreach($made in 'Audio/Laser.wav','Materials/Bricks.material'){Assert-File "$root/again/Game/$made.meta" '^ASSET1 \S+\nRECIPE '}
if($again.sound -ne $first.sound){throw 'The same sliders gave another sound'}
if($again.material -eq $first.material){throw 'The material did not change'}
Assert-File "$root/record/Studio.log" 'Recorded play Play: the same'
Write-Level "$root/record/Game/Levels/Room.level" ($rows+(Format-Object Wall '0 1 0' '40 4 40' 1))
Invoke-Aqua walled -Game "$root/record/Game" -Commands 'playtest check Play'
Assert-File "$root/walled/Studio.log" 'Recorded play Play: After [\d.]+ s the player is'
# A click in the 3D view walks, as in the exported game. The record has the way as keys, so it goes the same way without a mouse.
$eye=(Format-Object Eye '16 18 -22' -Turn '-0.785398 0.61548 -0.523599' -Visible 0)
Write-Level "$root/clicked.level" ($rows+$eye) 'COMPONENTS 3','0 Navigation 2 width 30 depth 30','0 ClickToWalkComponent 0','2 Camera 1 flat 13'
New-Item "$root/Clicked" -ItemType Directory | Out-Null;Copy-Item $game/* "$root/Clicked" -Recurse;Copy-Item "$root/clicked.level" "$root/Clicked/Levels/Room.level"
Invoke-Aqua click -Game "$root/Clicked" -Commands 'playtest record Click' -Clicks '-|-|-|box:700,330,700,330|-|-|-|-|-|-' -Frame 420 -Then 330,'playtest stop','playtest check Click'
Assert-File "$root/click/Studio.log" 'Recorded play Click: the same'
$places=@(Get-Content "$root/click/Game/Playtests/Click.play" | Where-Object {$_ -match '^at '} | ForEach-Object {,[float[]]($_.Substring(3) -split ' ')})
if([Math]::Abs($places[-1][0]-$places[0][0])+[Math]::Abs($places[-1][2]-$places[0][2]) -lt 1){throw 'A click in the 3D view did not walk'}
# The mouse draws a curve between two keys, and then the brush puts stones on a box, on the ground and nowhere else.
Wait-Runs @((Start-Aqua curve -Game $game -Commands 'goto 0 1 0','spawn box' -Clicks "$animate|anim key 0|-|anim way|anim way 7|-|-|slide:anim handle 1|-|-|-"),
    (Start-Aqua brush -Game $game -Commands 'goto 0 .5 0','spawn box','goto 8 1 8','spawn sphere','place Sphere 0 1 0 0.4 5','place Sphere 0 1 0 6 60','select Box' -Clicks 'tools|place objects|-|-|-|slide:view|-|-|Save|-|-'))
Assert-File "$root/curve/Game/Animations/Box.anim" 'key 0 .* curve (?!0\.4 )\S+ \S+ 0\.2 1\s'
$placed=@(Get-Content "$root/brush/Game/Levels/Room.level" | Where-Object {$_ -match '^"Sphere copy"'} | ForEach-Object {[float]($_ -split '"')[6].Trim().Split(' ')[1]})
$command=[int]((Read-Text "$root/brush/Studio.log") -replace '(?s)^.*Placed (\d+).*$','$1')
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
$shapes='box','sphere','bean','cylinder','cone','pyramid','ramp','ring','circle','square','sheet'
$x=-5.2
$row=foreach($shape in $shapes){"goto $x 1 3";"spawn $shape";$x+=1.3} # Behind what was made.
Invoke-Aqua export -Game "$root/make/Game" -Commands ($row+'save','export "../out/Room" "Room"')
$names=Get-Content "$root/export/Game/Levels/Room.level" | Select-Object -Skip 6 -First $shapes.Count | ForEach-Object {($_ -split '"')[1].ToLower()}
if("$names" -ne "$shapes"){throw "Wrong shapes: $names"}
$games=foreach($run in @('d3d11',100),@('vk',100),@('gl',100),@('d3d11',160)){Start-Game "game-$($run -join '-')" "$root/export/out/Room/Room.exe" -Frame $run[1] -Api $run[0]}
Wait-Runs $games
$views=foreach($g in $games){,[Picture]::Middle($g.picture)}
$vk,$gl,$moved=foreach($k in 1..3){[Picture]::Differ($views[0],$views[$k])}
if($moved -lt .1){throw "Nothing moves in the game: $moved"}
if($vk -gt .5 -or $gl -gt .5){throw "The games do not agree: $vk $gl"}
'Eleven shapes, scripts by dragging, a recorded animation, pixel art and the exported game passed. Differences, 0 to 255: Vulkan {0:n2}, OpenGL {1:n2}, later {2:n2}' -f $vk,$gl,$moved
