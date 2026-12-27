# A person plays a room once. A film shows that play from two sides, with a slow part and a stop: the length, the picture of the cut, and
# the place of a moving box in the pictures. The same film twice gives the same pictures. AQUA makes such a film with the mouse, and its movie.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
Write-Game $game (Format-Object Ground '0 -0.5 0' '60 1 40' 1 -Color '0.1 0.1 0.1'),(Format-Object 'Player start' '0 0.1 -6' -Visible 0),
    (Format-Object Box '-6 4 4' '1 1 1' -Color '1 0 0'),(Format-Object Man '20 0 0' '0.6 1.8 0.6' -Color '0 0 1' -Model '@bean' -Visible 0) 'COMPONENTS 1','2 Move 6 x 12 y 0 z 0 seconds 3 wait 0 channel 0'
New-Home $root -Export
Invoke-Aqua record '--project Game' -Commands 'playtest record' -Then 260,'playtest stop' -Frame 300
# At 2 s of the film the play is at 2.25 s, and from 3 s on it stands still at 2.5 s.
Set-Content "$game/Film.sequence" 'length 4','play 1 "Playtests/Play.play"','figure "Man"','speed 1 0.25','speed 3 0','shot 0 eye 0 4 -16 look 0 4 4 fov 40',
    'shot 1.5 eye 0 4 24 look 0 4 4 fov 40','say 0.2 1 Ann Look at that.' -Encoding ascii
Invoke-Aqua export '--project Game' -Commands 'export ../out/Room Room'
# The same with the mouse, in a copy of the project: the play, its slow part, and a camera that goes along with the box.
$made='+ Recorded play|cut figure|object Man|ctrl:cut from|type:1|cut whole|cut 1 0|cut hold|object Box|ctrl:cut blur|type:0.5|ruler|+ Speed|ctrl:cut speed|type:0.5|cut save'
Wait-Runs @((Start-Aqua movie '--project Game' -Commands 'movie Film.sequence' -Frame 30),(Start-Aqua made -Game $game -Commands 'goto 0 3 0','cutscene Made.sequence' -Clicks $made))
$stills='30,89,90,120,121,122,200,230'
$film="--play `"$game/Playtests/Play.play`" --film `"$game/Film.sequence`" --movie Movie.mp4 4 --size 1280 720 --stills $stills"
$runs=@(foreach($n in 1,2){Start-Run "film$n" "$root/out/Room/Room.exe" "$root/film$n" $film "$root/film$n/player-error.txt"})
$runs+=@(foreach($frame in 90,135,150){Start-Run "play$frame" "$root/out/Room/Room.exe" "$root/play$frame" "--d3d11 --play `"$game/Playtests/Play.play`" --poses $frame --screenshot picture --screenshot-frame $($frame+5)" "$root/play$frame/player-error.txt"})
Wait-Runs $runs
foreach($n in $stills -split ','){
    if((Get-FileHash "$root/film1/still-$n.tga").Hash -ne (Get-FileHash "$root/film2/still-$n.tga").Hash){throw "Picture $n is not the same in the second film"}
}
# The middle of the red box, in pixels.
function Get-Red($n){
    $p=[Picture]::new("$root/film1/still-$n.tga");$sum=0;$count=0
    for($y=200;$y -lt 460;$y+=4){for($x=0;$x -lt $p.Width;$x++){if($p.At($x,$y,2) -gt 55 -and $p.At($x,$y,1) -lt 45 -and $p.At($x,$y,0) -lt 45){$sum+=$x;$count++}}}
    if($count -lt 20){throw "No box in picture $n"}
    $sum/$count
}
# Where the box is, for a camera at 20 m from its way. side: 1 from the front, -1 from the back.
function Get-Pixel($frame,$side){640+$side*(Read-Poses "$root/play$frame/poses.txt").Box[0]/(19.5*[Math]::Tan(20*[Math]::PI/180)*1280/720)*640}
$red=@{};foreach($n in $stills -split ','){$red[$n]=Get-Red $n}
foreach($case in @('30',90,1),@('120',135,-1),@('200',150,-1),@('230',150,-1)){
    $n,$frame,$side=$case;$want=Get-Pixel $frame $side
    "Picture ${n}: the box is at $([Math]::Round($red[$n],1)), and the play says $([Math]::Round($want,1))"
    if(!(Test-Near $red[$n] $want 6)){throw "The box is not where the play had it in picture $n"}
}
if($red['89'] -le 640 -or $red['90'] -ge 640){throw "The cut is not in picture 90: $($red['89']) and $($red['90'])"}
$one=$red['120']-$red['121'];$two=$red['121']-$red['122']
"In slow motion the box goes $one and $two pixels"
if($one -lt 0.3 -or $two -lt 0.3 -or $one -gt 1.5 -or $two -gt 1.5){throw 'Slow motion has no pictures between two steps'}
# The length is in the file: "mvhd", then version, two dates, units in a second, and units.
$movie=[IO.File]::ReadAllBytes("$game/Movies/Film.mp4")
$at=[Text.Encoding]::GetEncoding(28591).GetString($movie).IndexOf('mvhd')
$number={param($i) [BitConverter]::ToUInt32([byte[]]($movie[($i+3)..$i]),0)}
$seconds=(& $number ($at+20))/(& $number ($at+16))
"The movie from AQUA has $([Math]::Round($seconds,2)) s"
if(!(Test-Near $seconds 4 0.05)){throw 'The movie has another length'}
Assert-File "$root/made/Game/Made.sequence" '^play 1 "Playtests/Play.play"','^figure "Man"','^shot 0 .* blur 0.5 follow "Box"','^speed \S+ 0.5'
'Film checks passed: play from two sides, slow motion, a stop, the cut, the length, twice the same, made with the mouse'
