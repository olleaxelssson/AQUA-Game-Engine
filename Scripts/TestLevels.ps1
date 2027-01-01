# A project with two levels: goes through an exit in AQUA and back with Stop, then exports the game, plays it with a changed key and goes on after a restart.
. "$PSScriptRoot/Testing.ps1"
Add-Type -AssemblyName System.Drawing
$limit=40
New-Home $root -Export
$levels="$root/Game/Levels"
$floor=Format-Object Floor '0 -0.5 0' '30 1 30' 1
# In Main the player walks +Z over the plate and through the gate. In Cave the player looks at +X, where a gate leads back.
Write-Level "$levels/Cave.level" $floor,(Format-Object 'Player start 2' '5 0 5' -Body 1 -Turn '0 -1.5708 0'),(Format-Object 'Way back' '10 1 5' '0.4 2 2' 1 -Trigger 1)
Write-Game "$root/Game" $floor,(Format-Object 'Player start' '0 0 -6' -Body 1),(Format-Object Plate '0 0.5 -5' '1 1 0.4' 1 -Trigger 1),(Format-Object Gate '0 1 -3.6' '2 2 0.4' 1 -Trigger 1),(Format-Object Trap '8 1 0' '1 2 1' 1 -Trigger 1) @() Main 'Two Levels'
$picture=New-Object Drawing.Bitmap 200,100
[Drawing.Graphics]::FromImage($picture).Clear([Drawing.Color]::FromArgb(255,250,20,90))
$picture.Save("$root/Game/Icon.png")
$log="$root/Studio.log"
function Invoke-Level($run,$level,$commands,$then){ # Leaves only the log of this run.
    Remove-Item $log -ErrorAction SilentlyContinue
    Invoke-Aqua $run "--project Game --open Levels/$level.level" -Commands $commands -Then $then -Frame 260
}
$exit='component Exit level Levels'
Invoke-Level prepare Main 'select Gate',"$exit/Cave.level start 2 stay 1",'component Vanish','select Plate','component Switch channel 3','component Remember channel 3','select Trap',"$exit/Cave.level start 2",'component Move x 0 y 0 z 4 seconds 1 wait 0.5','save'
Invoke-Level cave Cave 'select "Way back"',"$exit/Main.level",'save'
Assert-File "$levels/Main.level" 'FILES 2','"Cave\.level"' # A path beside the level.
$main=[IO.File]::ReadAllText("$levels/Main.level")
# The trap comes to a player who stands still. Stop brings back the scene, and saving it changes nothing.
Invoke-Level play Main 'goto 8 1 4','walk' (180,'stop','select Gate','save')
Assert-File $log 'Entered Cave\.level' '\[error\]','No object'
if([IO.File]::ReadAllText("$levels/Main.level") -ne $main){throw 'Playing changed the scene'}
# The export begins in the startup scene, not in the open one.
Invoke-Level export Cave 'export "../out/Two Levels" "Two Levels"'
Assert-File $log 'begins in Main\.level'
& "$PSScriptRoot/Unpack.ps1" "$root/out/Two Levels/data.pack" "$root/unpacked"
$made=(Get-ChildItem "$root/unpacked" -Filter *.level).Name -join ' '
if($made -ne 'game.level level1.level'){throw "The game has the levels $made"}
if(Select-String -Quiet ':[/\\]' "$root/unpacked/*.level"){throw 'A level names a folder of this computer'}
$icon=[Drawing.Icon]::ExtractAssociatedIcon("$root/out/Two Levels/Two Levels.exe".Replace('/','\')).ToBitmap()
$middle=$icon.GetPixel($icon.Width/2,$icon.Height/2)
if([math]::Abs($middle.R-250)+[math]::Abs($middle.G-20)+[math]::Abs($middle.B-90) -gt 6 -or $icon.GetPixel($icon.Width/2,1).A){throw "The game does not have the project's icon: $middle"}
# A later version of the game: the floor is a new object at the end of the list, so all others have other places in it.
Invoke-Level later Main 'select Floor','duplicate','select Floor','delete','select "Floor copy"','save','export "../out/Later" "Two Levels"'
if([IO.File]::ReadAllText("$levels/Main.level") -eq $main){throw 'The later version is the same'}
# An exit to a level without that start is refused, by name.
[IO.File]::WriteAllText("$levels/Main.level",($main -replace '(Exit \d+ )start 2','$1start 4'))
Invoke-Level refuse Main 'export "../out/Broken" "Broken"'
Assert-File $log 'Cave\.level needs an object named Player start 4'
if(Test-Path "$root/out/Broken"){throw 'A refused export left files'}
# The first language of a level is not saved as the choice of the player.
Write-Game "$root/Game" $floor,(Format-Object 'Player start' '0 0 -6' -Body 1),(Format-Object Words '8 1 0' -Body 1) @() Speak
[IO.File]::WriteAllText("$root/Game/Words.csv","Words,Svenska`nHello,Hej`n")
Invoke-Level words Speak 'select Words','component Language first 1 csv Words.csv','save'
Invoke-Level speak Speak 'export "../out/Speak" "Speak"'
Wait-Runs (Start-Game speak "$root/out/Speak/Speak.exe" '--ui-test --progress' -Frame 345)
Assert-File "$root/speak/Progress.txt" 'setting\.language'
if(Test-Path "$root/speak/Settings.txt"){Assert-File "$root/speak/Settings.txt" $null 'language [0-9]'}
$away=Join-Path $env:TEMP "engine levels $PID"
Move-Item "$root/out/Two Levels" $away
Rename-Item "$root/Game" 'Gone' # The game must not use the project.
function Start-Level($api,$frame=60,$flags='--progress',$game="$away/Two Levels.exe",$folder=$api){
    Remove-Item "$root/$folder/levels.log" -ErrorAction SilentlyContinue
    Start-Game $folder $game "--ui-test $flags" -Frame $frame -Api $api
}
# Frame, feet, yaw, objects in the level, kept values, the key for Forward, hidden objects.
function Read-Game($api){
    $rows=@{}
    Read-Rows "$root/$api/levels.log" | ForEach-Object {$rows[[int]$_[0]]=$_}
    $rows
}
# True if two rows have the player in one place.
function Test-Place($a,$b,$by=.05){(Test-Near $a[1] $b[1] $by) -and (Test-Near $a[3] $b[3] $by)}
# Where a saved game ended, as a row.
function Read-Place($file){@(0)+([IO.File]::ReadAllLines($file)[2] -split ' ')}
try{
    Wait-Runs @(foreach($api in $apis){Start-Level $api 345})
    $ends=@{}
    foreach($api in $apis){
        $rows=Read-Game $api
        $a=$rows[20];$b=$rows[140];$c=$rows[340]
        if($a[5] -ne '5' -or $a[6] -ne '0' -or $a[7] -ne 'W'){throw "$api starts at $a"}
        if($b[5] -ne '3' -or $b[6] -ne '1' -or !(Test-Near $b[4] 1.57 .01) -or !(Test-Near $b[3] 5 .1) -or [double]$b[1] -lt 5){throw "$api did not go to the cave: $b"}
        if($rows[220][7] -ne 'I'){throw "$api did not change the key: $($rows[220])"}
        if($c[5] -ne '5' -or $c[6] -ne '1'){throw "$api did not go back with the new key: $c"}
        if($a[8] -ne '0' -or $b[8] -ne '0' -or $c[8] -ne '1'){throw "${api}: the gate that vanished when the player left is there again: $c"}
        Assert-File "$root/$api/Progress.txt" '\A.*\n.*"game\.level"','^END\n?\z'
        $ends[$api]=Read-Place "$root/$api/Progress.txt"
    }
    $kept="$root/kept.txt"
    Copy-Item "$root/d3d12/Progress.txt" $kept
    # After a restart the player stands where the game ended, with the kept value. Then New game in the menu.
    Wait-Runs @(foreach($api in $apis){Start-Level $api 1000})
    foreach($api in $apis){
        $rows=Read-Game $api
        $a=$rows[20];$new=$rows[400]
        if(!(Test-Place $a $ends[$api]) -or $a[6] -ne '1'){throw "$api did not go on at $($ends[$api]): $a"}
        if(Test-Near $a[3] -6 .3){throw "$api ended at the start, so this shows nothing"}
        if(!(Test-Place $new (0,0,0,-6)) -or $new[6] -ne '0'){throw "New game did nothing in ${api}: $new"}
        # The second saved game begins at the start and walks. Then the first one goes on where it was.
        $one=$rows[500];$two=$rows[520];$walked=$rows[600];$back=$rows[700]
        if([double]$one[3] -lt -5.8 -or !(Test-Near $two[3] -6 .05) -or [double]$walked[3] -lt [double]$one[3]+1 -or !(Test-Near $back[3] $one[3] .05)){throw "Saved games in ${api}: $one / $two / $walked / $back"}
        # Saved by hand, then 1.5 m further, and back to that save. Its picture shows the game and not the menu.
        $hand,$gone,$again=$rows[760],$rows[880],$rows[960]
        $far=foreach($row in $gone,$again){[math]::Abs([double]$row[3]-[double]$hand[3])+[math]::Abs([double]$row[1]-[double]$hand[1])}
        if($far[0] -lt 1 -or $far[1] -gt .05){throw "Saved by hand in ${api}: $hand / $gone / $again"}
        $shot=[Drawing.Image]::FromFile("$root/$api/Saves/Save 1.png");$wide=$shot.Width;$shot.Dispose()
        if($wide -ne 320 -or !(Test-Path "$root/$api/Saves/Save 1.txt")){throw "The picture of the save is $wide wide in $api"}
        Assert-File "$root/$api/Progress.txt" '\A.*\n"\d+" "game\.level"$'
        Assert-File "$root/$api/Progress 2.txt" '\A.*\n"\d+" "level1\.level"$'
        Assert-File "$root/$api/Settings.txt" 'sound 0\.(49|5)','music 0\.(49|5)','effects 1','quality 1','sync 0','textures 3','graphics.bloom 3','graphics.shadows 3'
    }
    # A damaged file is set aside. A game with other levels begins at the start, with the kept value.
    New-Item "$root/legacy","$root/recent" -ItemType Directory -Force | Out-Null
    Set-Content "$root/d3d12/Progress.txt" (Get-Content $kept -Raw).Substring(0,200)
    [IO.File]::WriteAllText("$root/legacy/Progress.txt",((Read-Text $kept) -replace '(?m)^(ROWS|\d+) ".*\n','' -replace '(?<=^PROGRESS1\s+)"\d+"','"1"'))
    # But a saved game that knows its objects goes on in the changed level: at its place, and with the gate gone.
    New-Item "$root/later" -ItemType Directory | Out-Null
    Copy-Item $kept "$root/later/Progress.txt"
    # Where there is no ground now, the player would fall without an end. Such a game goes on at the start of its level.
    New-Item "$root/void" -ItemType Directory | Out-Null
    $rows=(Read-Text $kept) -split "`n";$rows[2]='500 -30 500 500 0 500 0';[IO.File]::WriteAllText("$root/void/Progress.txt",$rows -join "`n")
    # The saved game that was played last goes on.
    Copy-Item $kept "$root/recent/Progress 2.txt"
    (Get-Item "$root/recent/Progress 2.txt").LastWriteTime=(Get-Date).AddMinutes(1)
    Wait-Runs @((Start-Level d3d12),(Start-Level d3d12 -Folder legacy),(Start-Level d3d12 -Folder recent),(Start-Level d3d12 -Game "$root/out/Later/Two Levels.exe" -Folder later),(Start-Level d3d12 -Folder void))
    $cut,$other,$last,$later,$void=foreach($run in 'd3d12','legacy','recent','later','void'){,(Read-Game $run)[20]}
    $place=Read-Place $kept
    if($cut[3] -ne '-6' -or $cut[6] -ne '0' -or !(Test-Path "$root/d3d12/Progress.txt.broken")){throw "A damaged file: $cut"}
    if($other[3] -ne '-6' -or $other[6] -ne '1'){throw "Other levels: $other"}
    if(!(Test-Near $last[3] $place[3] .05) -or $last[6] -ne '1'){throw "The last saved game did not go on: $last"}
    if(!(Test-Place $later $place) -or $later[6] -ne '1' -or $later[8] -ne '1'){throw "The later version did not go on at $place : $later"}
    if(!(Test-Place $void (0,0,0,-6)) -or $void[6] -ne '1'){throw "A saved game without ground did not go on at the start: $void"}
    # The key stays after a restart, so W does nothing. A broken file gives the default keys.
    Set-Content "$root/legacy/Controls.txt" 'jump Banana'
    Wait-Runs @((Start-Level d3d12 400 ''),(Start-Level d3d12 400 '' -Folder legacy))
    $rows=Read-Game d3d12
    if($rows[20][7] -ne 'I' -or $rows[140][5] -ne '5' -or !(Test-Near $rows[140][3] -6 .1)){throw "The new key did not stay: $($rows[140])"}
    if((Read-Game legacy)[20][7] -ne 'W'){throw 'A broken controls file did not give the default keys'}
}finally{
    Remove-Item -LiteralPath $away -Recurse -Force
}
'Exits in AQUA, Stop, saving, an export with two levels from the startup scene, a missing start, a remembered channel, a changed key that stays after a restart, a broken controls file, going on after a restart, New game, two saved games, damaged progress, progress of other levels, a place without ground, the settings menu and the icon passed on Direct3D 12'
