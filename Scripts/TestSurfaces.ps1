# Maps of terrain layers and the other settings of Docs/Surfaces: the commands and their limits, undo, save, load, a file that moved, and an
# exported game without the folder Cache on each graphics API. A rough and a smooth layer of one color differ there.
. "$PSScriptRoot/Testing.ps1"
Add-Type -AssemblyName System.Drawing
Write-Game "$root/Game" (,(Format-Object 'Player start' '0 0.1 0')) @() Field
New-Item "$root/Game/Assets" -ItemType Directory -Force | Out-Null
foreach($p in @('bumps',{param($x,$y) $s=[Math]::Sin($x*.39)*50;[Drawing.Color]::FromArgb(255,128+$s,128,228)}),@('smooth',{param($x,$y)[Drawing.Color]::FromArgb(255,255,30,0)})){
    $b=[Drawing.Bitmap]::new(64,64)
    for($y=0;$y -lt 64;$y++){for($x=0;$x -lt 64;$x++){$b.SetPixel($x,$y,(& $p[1] $x $y))}}
    $b.Save("$root/Game/Assets/$($p[0]).png");$b.Dispose()
}
$view='goto 0 1.7 -4','turn 0'
$make='terrain 32 32','layer_maps 1 Assets/bumps.png Assets/smooth.png'
$on=Start-Aqua on -Game "$root/Game" -Level Field -Commands ($view+$make+'exact 1','natural_light 32','fog_shade .5','save','export "../out/On" "On"') -Then 260,'play' -Frame 330
$off=Start-Aqua off -Game "$root/Game" -Level Field -Commands ($view+$make+'undo','save','export "../out/Off" "Off"') -Frame 330
$bad=Start-Aqua bad -Game "$root/Game" -Level Field -Commands 'terrain 32 32','layer_maps 5 none none' -Then 60,'layer_maps 1 none missing.png' -Frame 80
Wait-Runs $on,$off,$bad
Assert-File "$root/on/Game/Levels/Field.level" '(?m)^GROUNDMAPS 1$'
Assert-File "$root/on/Game/Levels/Field.level" '(?m)^EXACT 1 0?\.5$'
Assert-File "$root/on/Game/Levels/Field.level" 'Assets/smooth.png'
Assert-File "$root/off/Game/Levels/Field.level" $null 'GROUNDMAPS|EXACT'
Assert-File "$root/bad/Studio.log" 'Use layer 1 to 4'
Assert-File "$root/bad/Studio.log" 'No file missing.png'
# Moved with its .meta by another program: the level finds it, and what it saves has the new place.
New-Item "$root/on/Game/Moved" -ItemType Directory -Force | Out-Null
Move-Item "$root/on/Game/Assets/smooth.png","$root/on/Game/Assets/smooth.png.meta" "$root/on/Game/Moved"
Invoke-Aqua on -Folder "$root/on" '--project Game' -Commands 'save' -Frame 60
Assert-File "$root/on/Game/Levels/Field.level" 'Moved/smooth.png' 'Assets/smooth.png'
if(Get-ChildItem "$root/on/out" -Recurse -Directory -Filter Cache){throw 'The export has the folder Cache of AQUA'}
$runs=foreach($api in $apis){Start-Game "on-$api" "$root/on/out/On/On.exe" -Frame 300 -Api $api;Start-Game "off-$api" "$root/off/out/Off/Off.exe" -Frame 300 -Api $api}
Wait-Runs $runs
foreach($api in $apis){
    $a,$b=foreach($side in 'on','off'){[Picture]::new("$root/$side-$api/picture.tga")}
    $changed=0
    for($x=.1;$x -lt .9;$x+=.05){for($y=.6;$y -lt .95;$y+=.05){if([Math]::Abs($a.At([int]($a.Width*$x),[int]($a.Height*$y),1)-$b.At([int]($b.Width*$x),[int]($b.Height*$y),1)) -gt 6){$changed++}}}
    if($changed -lt 30){throw "$api shows no maps on the ground: $changed of 119 places"}
    "$($api): the maps change $changed of 119 places"
}
# The example: E starts the rain, which makes the street wet and bright with the lights that it mirrors.
$street=foreach($keys in @('dry','-'),@('rain','key:E')){Start-Aqua $keys[0] -Game "$EngineRoot/Projects/Surfaces" -Level 'Wet street' -Commands 'big_view 1','play' -Clicks "-|-|-|-|-|-|-|-|-|-|$($keys[1])" -Frame 1300}
Wait-Runs $street
$a,$b=foreach($r in $street){[Picture]::new($r.picture)}
$changed=0
for($x=.3;$x -lt .7;$x+=.02){for($y=.7;$y -lt .95;$y+=.05){if([Math]::Abs($a.At([int]($a.Width*$x),[int]($a.Height*$y),0)-$b.At([int]($b.Width*$x),[int]($b.Height*$y),0)) -gt 8){$changed++}}}
if($changed -lt 25){throw "The rain of the example changes only $changed of 100 places of the street"}
"The rain of the example changes $changed of 100 places of the street"
'Surface checks passed'
