# Plants that cover the ground by rules, see Docs/Vegetation: the commands and their limits, undo, save, load, the reason at a place, and an exported
# game on each graphics API, where it shows and the brush took a part away. Then both levels of the example start.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (,(Format-Object 'Player start' '0 0.1 0')) @() Field
New-Item "$root/Game/Assets" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Projects/Vegetation/Assets/Models/meadow grass.glb" "$root/Game/Assets/Turf.glb"
$view='goto 0 1.7 -6','turn 0'
$make='spawn Assets/Turf.glb','rename Turf','terrain 32 32','plants Turf 1 1 1.4 1 40 0 .1','cover 1 9 3 0'
$on=Start-Aqua on -Game "$root/Game" -Level Field -Commands ($view+$make+'lively 1','grow 6 4 5 -8','growth 1 6 4','growth 1 -6 4','save','export "../out/On" "On"') -Frame 330
$off=Start-Aqua off -Game "$root/Game" -Level Field -Commands ($view+$make+'undo','undo','save','export "../out/Off" "Off"') -Frame 330
$bad=Start-Aqua bad -Game "$root/Game" -Level Field -Commands ($make+'cover 1 90') -Frame 120
Wait-Runs $on,$off,$bad
Assert-File "$root/on/Game/Levels/Field.level" '(?m)^LIVELY 1$'
Assert-File "$root/on/Game/Levels/Field.level" '(?m)^COVER 1$'
Assert-File "$root/on/Game/Levels/Field.level" '(?m)^COVERMASK 1$'
Assert-File "$root/on/Studio.log" '0 %: Taken away with the brush'
Assert-File "$root/on/Studio.log" '100 %: It grows here'
Assert-File "$root/off/Game/Levels/Field.level" $null 'LIVELY|COVER'
Assert-File "$root/bad/Game/Levels/Field.level" $null 'COVER'
# Another program start reads and writes the same.
$before=Get-Content "$root/on/Game/Levels/Field.level" -Raw
Invoke-Aqua on -Folder "$root/on" '--project Game' -Commands 'save' -Frame 60
if((Get-Content "$root/on/Game/Levels/Field.level" -Raw) -ne $before){throw 'The level changes when it is saved again'}
$runs=foreach($api in $apis){Start-Game "on-$api" "$root/on/out/On/On.exe" -Frame 300 -Api $api;Start-Game "off-$api" "$root/off/out/Off/Off.exe" -Frame 300 -Api $api}
Wait-Runs $runs
foreach($api in $apis){
    $a,$b=foreach($side in 'on','off'){[Picture]::new("$root/$side-$api/picture.tga")}
    $changed=0
    for($x=.05;$x -lt .95;$x+=.03){for($y=.55;$y -lt .95;$y+=.04){if([Math]::Abs($a.At([int]($a.Width*$x),[int]($a.Height*$y),1)-$b.At([int]($b.Width*$x),[int]($b.Height*$y),1)) -gt 6){$changed++}}}
    if($changed -lt 60){throw "$api shows no grass: $changed of 300 places"}
    "$($api): the grass changes $changed of 300 places"
}
$runs=foreach($level in 'Woodland trail','Wetland road'){Start-Aqua ($level -replace ' .*') -Game "$EngineRoot/Projects/Vegetation" -Level $level -Commands 'big_view 1','play' -Frame 400}
Wait-Runs $runs
'Vegetation checks passed'
