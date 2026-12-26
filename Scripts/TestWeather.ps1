# A street with a lamp, a shelter, sounds of the night and rain. One day takes 24 seconds. AQUA and an exported game on each graphics API
# must show the same evening. -Visible measures the graphics card with and without the lamp's shadows and the rain.
param([switch]$Visible)
. "$PSScriptRoot/Testing.ps1"
$wood=@{Body=1;Color='0.5 0.3 0.25'}
$crate=@{Body=1;Color='0.6 0.45 0.25'}
$rows=(Format-Object 'Player start' '0 0.1 -9' -Color '1 1 1'),(Format-Object Sky -Color '1 1 1'),(Format-Object Street '0 -0.5 0' '60 1 60' 1 -Color '0.35 0.35 0.37'),
    (Format-Object Roof '-4 3 2' '5 0.2 5' @wood),(Format-Object 'Post A' '-6.3 1.5 -0.3' '0.2 3 0.2' @wood),(Format-Object 'Post B' '-1.7 1.5 -0.3' '0.2 3 0.2' @wood),
    (Format-Object 'Post C' '-6.3 1.5 4.3' '0.2 3 0.2' @wood),(Format-Object 'Post D' '-1.7 1.5 4.3' '0.2 3 0.2' @wood),
    (Format-Object Crate '1.2 0.5 -1.5' @crate),(Format-Object 'Tall crate' '3.4 1 1.5' '1 2 1' @crate),(Format-Object Pole '2 1.75 0.6' '0.1 3.5 0.1' 1 -Color '0.2 0.2 0.2'),
    (Format-Object House '6 3 10' '8 6 6' 1 -Color '0.6 0.6 0.55'),(Format-Object Bulb '2 3.6 0' '0.2 0.2 0.2' -Color '1 0.9 0.6' -Cast 0)
function Save-Street($name,$shadows,$rain){
    $file="$root/Game/Levels/$name.level"
    Write-Level $file $rows -Lamps '1 2 3.4 0 0 -1 0 1 0.72 0.4 30 14 0.35 0.5' 'COMPONENTS 2','1 Day 3 channel 7 hour 16 minutes 0.4',"1 Weather 4 channel 7 clouds $(0.6*$rain) fade 2 rain $rain",
        'SOUNDS 1','12 "../Assets/crickets.wav" 2 1 7 1 25','LAMPS 1 1 1 1',"0 $shadows 7"
    [IO.File]::WriteAllText($file,(Read-Text $file).Replace(' 0.55 1 -0.4 3.4 ',' 0.55 1 0.4 3.4 ')) # The sun of the afternoon.
}
Save-Street Street 1 1
Save-Street Plain 0 0
New-Item "$root/Game/Assets" -ItemType Directory | Out-Null
Copy-Item "$EngineRoot/Runtime/assets/hum.wav" "$root/Game/Assets/crickets.wav"
# Stop must bring back the day. The picture of play is taken at 22:00, 360 steps after 16:00.
Wait-Runs @((Start-Aqua play -Game "$root/Game" -Level Street -Commands 'goto 0 1.7 -9','turn 0','walk' -Frame 372),
    (Start-Aqua stop -Game "$root/Game" -Level Street -Commands 'play' -Then 300,'stop','select Roof','save' -Frame 400),
    (Start-Aqua export -Game "$root/Game" -Level Street -Commands 'export "../out/Street" "Street"'),(Start-Aqua plain -Game "$root/Game" -Level Plain -Commands 'export "../out/Plain" "Plain"'))
$sun,$lamp=@(Read-Rows "$root/stop/Game/Levels/Street.level")[0,1]
if($lamp[10] -ne '30'){throw "Playing changed the lamp: $lamp"}
if(!(Test-Near $sun[3] 1 .001) -or !(Test-Near $sun[5] 3.4 .001)){throw "Playing changed the sun: $sun"}
$street="$root/export/out/Street/Street.exe"
if($Visible){$window='Normal'}
Wait-Runs @((Start-Game noon $street -Frame 5),(Start-Game dusk $street -Frame 100);foreach($api in $apis){Start-Game "night-$api" $street -Frame 360 -Api $api})
$noon,$dusk,$night,$vk,$gl=foreach($run in 'noon','dusk','night-d3d11','night-vk','night-gl'){,[Picture]::Middle("$root/$run/picture.tga")}
$light=foreach($view in $noon,$dusk,$night){($view | Measure-Object -Average).Average}
if($light[0] -le $light[1]*1.5 -or $light[1] -le $light[2]*1.3){throw "Evening does not get darker: $light"}
$others=[ordered]@{Vulkan=$vk;OpenGL=$gl;AQUA=[Picture]::Middle("$root/play/play.tga",232,112,763,328)}
$differences=foreach($name in $others.Keys){
    $by=[Picture]::Differ($night,$others[$name])
    if($by -gt 4){throw "$name shows another night: $by"}
    '{0} {1:n2}' -f $name,$by
}
if([Picture]::Differ($night,$dusk) -lt 12){throw 'The comparison cannot tell night from dusk'}
# The whole evening and night. Lamps, sounds and rain come at 18:00.
Set-Content "$root/route.txt" '0 -6 0.1' -Encoding ascii
$programs=@{Street=$street;Plain="$root/plain/out/Plain/Plain.exe"}
Wait-Runs @(foreach($api in $apis){foreach($game in 'Street','Plain'){
    $run=Start-Game "$game-$api" $programs[$game] '--route ../route.txt' -Api $api
    if($Visible){$null=$run.process.WaitForExit(60000)} # One after the other: they share the graphics card.
    $run
}})
function Get-Middle($values){@($values | Sort-Object)[[Math]::Floor(@($values).Count/2)]}
# True if a column has only this value.
function Test-Only($rows,$column,$value){!($rows | Where-Object {$_[$column] -ne $value})}
foreach($api in $apis){
    $cost=@{}
    foreach($game in 'Street','Plain'){
        # Column 1 and 2: ms of the program and with the driver, 13: ms of the graphics card, then sounds, hour and rain.
        $steps=@(Read-Rows "$root/$game-$api/route.log" | ForEach-Object {,[double[]]$_})
        $day=@($steps | Where-Object {$_[15] -gt 17 -and $_[15] -lt 17.9}); $late=@($steps | Where-Object {$_[15] -gt 21 -and $_[15] -lt 24})
        if(!$day.Count -or !$late.Count){throw "$game-$api did not live through the evening"}
        if(!(Test-Only $day 14 0) -or !(Test-Only $late 14 1)){throw "$game-$api does not play the sound of the night at night only"}
        if($game -eq 'Street' -and (!(Test-Only $day 16 0) -or !(Test-Only $late 16 1))){throw "$api does not rain at night only"}
        if($game -eq 'Plain' -and !(Test-Only $steps 16 0)){throw 'It rains in the game without rain'}
        $cost[$game]=Get-Middle ($late | ForEach-Object {$_[13]})
        $cost["$game program"]=Get-Middle ($late | ForEach-Object {$_[1]})
        $cost["$game worst"]=($steps[20..($steps.Count-1)] | ForEach-Object {$_[$(if($Visible){2}else{1})]} | Measure-Object -Maximum).Maximum
    }
    '{0}: graphics card {1:n3} ms, {2:n3} ms without lamp shadows and rain; program {3:n2} and {4:n2} ms; worst frame {5:n1} ms' -f $api,$cost.Street,$cost.Plain,$cost['Street program'],$cost['Plain program'],$cost['Street worst']
}
"Day, night, lamp shadows, rain and sounds passed in AQUA and on Direct3D 11, Vulkan and OpenGL. Differences from Direct3D 11, 0 to 255: $($differences -join ', ')"
