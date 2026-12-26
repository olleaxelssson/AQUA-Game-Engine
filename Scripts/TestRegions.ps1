# A world of nine regions in a line, 1 km long. Plays it in AQUA, exports it, and lets the player go to the end and back on each graphics API.
# Windows slows down programs in hidden windows. Use -Visible to measure the time of whole frames.
param([switch]$Visible)
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root -Export
$game="$root/Game"
New-Item "$game/Assets" -ItemType Directory -Force | Out-Null
# Each region has its own floor, 160 solid objects, a model and a texture of 1024 x 1024 of its own. The first has a coin on the way.
$random=New-Object Random 5
$pixels=New-Object byte[] (1024*1024*3)
$head=[Text.Encoding]::ASCII.GetBytes("P6`n1024 1024`n255`n")
foreach($k in 0..8){
    $random.NextBytes($pixels)
    [IO.File]::WriteAllBytes("$game/Assets/noise$k.ppm",$head+$pixels)
    Copy-Item "$EngineRoot/Runtime/assets/crystal.obj" "$game/Assets/crystal$k.obj"
    $objects=@(Format-Object "Floor $k" '0 -0.5 0' '60 1 120' 1 -Texture "../Assets/noise$k.ppm")
    foreach($i in 0..159){
        $x=(4+($i%8)*3)*$(if($i -band 8){-1}else{1}); $z=-57+[math]::Floor($i/16)*12+($i%5)
        $objects+=Format-Object "Stone $i" "$x 1 $z" '1 2 1' $(if($i%10 -eq 1){2}else{1}) -Model $(if($i%4){'@box'}else{"../Assets/crystal$k.obj"})
    }
    $tail=@()
    if($k -eq 0){$objects+=Format-Object Coin '0 0.5 20' -Body 1 -Trigger 1; $tail="COMPONENTS 1`n161 Vanish 0"}
    Write-Level "$game/Levels/Part$k.level" $objects $tail
}
Write-Game $game (@(Format-Object 'Player start' '0 0.1 0')+(0..8 | ForEach-Object {Format-Object "Region $_" "0 0 $($_*120)" -Model ''})) (
    @('COMPONENTS 9')+(1..9 | ForEach-Object {"$_ Region 1 distance 100"})+'FILES 9'+(0..8 | ForEach-Object {"$($_+1) 0 `"Part$_.level`""})) World
Invoke-Aqua play '--project Game' -Commands 'goto 0 1 0','walk' -Then 120,'stop','select "Region 3"','save' -Frame 200
Assert-File "$root/Studio.log" 'Loaded .*Part0.level: 162 objects','Saved' 'Loaded .*Part2.level','\serror\s.*' # Stop brought back the scene.
Assert-File "$game/Levels/World.level" '\ALEVEL9 10 ' 'Stone'
Invoke-Aqua export '--project Game' -Commands 'export "../out/Long World" "Long World"' -Frame 200
& "$PSScriptRoot/Unpack.ps1" "$root/out/Long World/data.pack" "$root/unpacked"
if(@(Get-ChildItem "$root/unpacked" -Filter *.level).Count -ne 10){throw 'The export does not have all regions'}
Set-Content "$root/route.txt" "0 900 60`n0 0 60" -Encoding ascii
if($Visible){$window='Normal'}
Wait-Runs @(foreach($api in $apis){
    $run=Start-Game $api "$root/out/Long World/Long World.exe" '--route ../route.txt' -Api $api
    if($Visible){$null=$run.process.WaitForExit(60000)} # One after the other: they share the graphics card.
    $run
}) -Seconds 90
$column=if($Visible){2}else{1}
foreach($api in $apis){
    # Frame, ms of the program, ms with the driver, feet, regions, waits, objects, MB, vertex buffers, hidden objects, next point.
    $rows=@(Read-Rows "$root/$api/route.log" | ForEach-Object {,[double[]]$_})
    $fell=@($rows | Where-Object {$_[4] -lt -.2}).Count
    $most,$objects=foreach($k in 6,8){($rows | ForEach-Object {$_[$k]} | Measure-Object -Maximum).Maximum}
    $end=$rows[-1]
    if($fell){throw "$api fell through the world in $fell frames"}
    if($most -gt 3 -or $objects -gt 500){throw "$api had $most regions and $objects objects at once"}
    if(!($rows | Where-Object {$_[5] -gt 895})){throw "$api did not reach the end"}
    $away=@($rows | Where-Object {$_[5] -gt 400})[0]
    if($away[11] -ne 0 -or $end[11] -ne 1){throw "$api forgot the coin: $($away[11]) and $($end[11]) hidden"}
    # The same place, before and after. The world must not grow.
    $before=@($rows | Where-Object {$_[5] -gt 300 -and $_[12] -eq 0})[0]; $again=@($rows | Where-Object {$_[5] -lt 300 -and $_[12] -eq 1})[0]
    if($again[9] -gt $before[9]+60 -or !(Test-Near $again[10] $before[10] 4)){throw "$api uses more memory after the trip: $($before[9]) and $($again[9]) MB, $($before[10]) and $($again[10]) buffers"}
    $changes=New-Object System.Collections.ArrayList; $calm=New-Object System.Collections.ArrayList
    for($i=5;$i -lt $rows.Count;$i++){
        $near=$false
        for($k=[math]::Max(1,$i-12);$k -le $i;$k++){if($rows[$k][6] -ne $rows[$k-1][6]){$near=$true}}
        if($near){$null=$changes.Add($rows[$i][$column])}else{$null=$calm.Add($rows[$i][$column])}
    }
    $c=$calm | Sort-Object; $b=$changes | Sort-Object
    "$(if($Visible){'Whole frames'}else{'Program only'}), "+'{0}: calm {1:n2} ms (99%: {2:n2}), at a change {3:n2} ms (worst {4:n1}), {5} waits, {6} and {7} MB' -f $api,$c[[int]($c.Count/2)],$c[[int]($c.Count*.99)],$b[[int]($b.Count/2)],$b[-1],$end[7],$before[9],$again[9]
}
'Regions in AQUA, Stop, export, 1.8 km of walking without a hole, a remembered change and steady memory passed on Direct3D 11, Vulkan and OpenGL'
