# A project with two levels: goes through an exit in AQUA and back with Stop, then exports the game, plays it with a changed key and goes on after a restart.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/build/cmake/bgfx","$root/Runtime","$root/Game/Levels" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
Copy-Item "$EngineRoot/build/cmake/bgfx/Player.exe","$EngineRoot/build/cmake/bgfx/redist" "$root/build/cmake/bgfx" -Recurse
foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
    $to=$root+$license.FullName.Substring($EngineRoot.Length)
    New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
    Copy-Item $license.FullName $to
}
function Save-Level($name,$objects){
    $rows=foreach($o in $objects){"`"$($o[0])`" `"@box`" `"`" $($o[1]) 0 $($o[2]) 0 $($o[3]) 0.5 0.5 0.5 0 0.9 1 1 0.5 0.2 1 1 -1 `"`" `"`" `"`" `"`" 0 0 0 1 1 `"`" `"`" 0 65535 $($o[4])"}
    [IO.File]::WriteAllText("$root/Game/Levels/$name.level","LEVEL9 $(@($objects).Count) 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 `"`"`n$($rows -join "`n")`nASSETS 0`n")
}
# In Main the player walks +Z over the plate and through the gate. In Cave the player looks at +X, where a gate leads back.
Save-Level 'Main' @(@('Floor','0 -0.5 0','0','30 1 30',0),@('Player start','0 0 -6','0','1 1 1',0),@('Plate','0 0.5 -5','0','1 1 0.4',1),@('Gate','0 1 -3.6','0','2 2 0.4',1),@('Trap','8 1 0','0','1 2 1',1))
Save-Level 'Cave' @(@('Floor','0 -0.5 0','0','30 1 30',0),@('Player start 2','5 0 5','-1.5708','1 1 1',0),@('Way back','10 1 5','0','0.4 2 2',1))
Add-Type -AssemblyName System.Drawing
$picture=New-Object Drawing.Bitmap 200,100
[Drawing.Graphics]::FromImage($picture).Clear([Drawing.Color]::FromArgb(255,250,20,90))
$picture.Save("$root/Game/Icon.png")
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Two Levels`" `"Levels/Main.level`"`n")
function Invoke-Studio($run,$level,$commands,$then){
    Set-Content "$root/$run.txt" $commands -Encoding ascii
    Set-Content "$root/$run-then.txt" $then -Encoding ascii
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project Game/Game.aqua-proj --open Levels/$level.level --screenshot $run --screenshot-frame 260 --run ../$run.txt --then 180 ../$run-then.txt"
    $null=$p.Handle
    if(!$p.WaitForExit(40000)){$p.Kill();throw "Studio did not finish: $run"}
    if($p.ExitCode){throw "Studio failed: $run"}
    Get-Content "$root/Studio.log" -Raw
}
$exit='component Exit level Levels'
$null=Invoke-Studio 'prepare' 'Main' "select Gate`n$exit/Cave.level start 2 stay 1`ncomponent Vanish`nselect Plate`ncomponent Switch channel 3`ncomponent Remember channel 3`nselect Trap`n$exit/Cave.level start 2`ncomponent Move x 0 y 0 z 4 seconds 1 wait 0.5`nsave" ''
$null=Invoke-Studio 'cave' 'Cave' "select `"Way back`"`n$exit/Main.level`nsave" ''
$main=[IO.File]::ReadAllText("$root/Game/Levels/Main.level")
if($main -notmatch 'FILES 2' -or $main -notmatch '"Cave.level"'){throw 'The exits were not saved with a path beside the level'}
# The trap comes to a player who stands still. Stop brings back the scene, and saving it changes nothing.
$log=Invoke-Studio 'play' 'Main' "goto 8 1 4`nwalk" "stop`nselect Gate`nsave"
if($log -notmatch 'Entered Cave.level'){throw "The exit did nothing in AQUA: $log"}
if($log -match '\[error\]' -or $log -match 'No object'){throw "Stop did not bring back the scene: $log"}
if([IO.File]::ReadAllText("$root/Game/Levels/Main.level") -ne $main){throw 'Playing changed the scene'}
# The export begins in the startup scene, not in the open one.
$log=Invoke-Studio 'export' 'Cave' 'export "../out/Two Levels" "Two Levels"' ''
if($log -notmatch 'begins in Main.level'){throw "Nothing exported: $log"}
& "$PSScriptRoot/Unpack.ps1" "$root/out/Two Levels/data.pack" "$root/unpacked"
$made=(Get-ChildItem "$root/unpacked" -Filter *.level).Name -join ' '
if($made -ne 'game.level level1.level'){throw "The game has the levels $made"}
if(Select-String -Quiet ':[/\\]' "$root/unpacked/*.level"){throw 'A level names a folder of this computer'}
$icon=[Drawing.Icon]::ExtractAssociatedIcon("$root/out/Two Levels/Two Levels.exe").ToBitmap()
$middle=$icon.GetPixel($icon.Width/2,$icon.Height/2)
if([math]::Abs($middle.R-250)+[math]::Abs($middle.G-20)+[math]::Abs($middle.B-90) -gt 6 -or $icon.GetPixel($icon.Width/2,1).A){throw "The game does not have the project's icon: $middle"}
# An exit to a level without that start is refused, by name.
[IO.File]::WriteAllText("$root/Game/Levels/Main.level",($main -replace '(Exit \d+ )start 2','$1start 4'))
$log=Invoke-Studio 'refuse' 'Main' 'export "../out/Broken" "Broken"' ''
if($log -notmatch 'Cave.level needs an object named Player start 4'){throw "A missing start was not reported: $log"}
if(Test-Path "$root/out/Broken"){throw 'A refused export left files'}
# The first language of a level is not saved as the choice of the player.
Save-Level 'Speak' @(@('Floor','0 -0.5 0','0','30 1 30',0),@('Player start','0 0 -6','0','1 1 1',0),@('Words','8 1 0','0','1 1 1',0))
[IO.File]::WriteAllText("$root/Game/Words.csv","Words,Svenska`nHello,Hej`n")
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Two Levels`" `"Levels/Speak.level`"`n")
$null=Invoke-Studio 'words' 'Speak' "select Words`ncomponent Language first 1 csv Words.csv`nsave" ''
$log=Invoke-Studio 'speak' 'Speak' 'export "../out/Speak" "Speak"' ''
$p=Start-Process "$root/out/Speak/Speak.exe" '--d3d11 --ui-test --screenshot speak --screenshot-frame 345 --progress' -WorkingDirectory "$root/out/Speak" -WindowStyle Hidden -PassThru
$null=$p.Handle
if(!$p.WaitForExit(40000)){$p.Kill();throw 'Speak did not finish'}
if($p.ExitCode -or [IO.File]::ReadAllText("$root/out/Speak/Progress.txt") -notmatch 'setting\.language'){throw "The level did not speak: $log"}
if((Get-Content "$root/out/Speak/Settings.txt" -Raw -ErrorAction SilentlyContinue) -match 'language [0-9]'){throw 'The first language was saved as a choice'}
$away=Join-Path $env:TEMP "engine levels $PID"
Move-Item "$root/out/Two Levels" $away
Rename-Item "$root/Game" 'Gone' # The game must not use the project.
function Start-Game($api,$run,$frames=400,$more='--progress'){
    $cwd="$root/$api"
    New-Item $cwd -ItemType Directory -Force | Out-Null
    Remove-Item "$cwd/levels.log" -ErrorAction SilentlyContinue
    $p=Start-Process "$away/Two Levels.exe" "--$api --ui-test --screenshot $run --screenshot-frame $frames $more" -WorkingDirectory $cwd -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name="$api $run";cwd=$cwd;process=$p}
}
# Frame, feet, yaw, objects in the level, kept values, the key for Forward, hidden objects.
function Read-Game($r){
    if(!$r.process.WaitForExit(40000)){$r.process.Kill();throw "$($r.name) did not finish"}
    if($r.process.ExitCode){throw "$($r.name) failed: $(Get-Content "$($r.cwd)/player-error.txt" -ErrorAction SilentlyContinue)"}
    $rows=@{}
    Get-Content "$($r.cwd)/levels.log" | ForEach-Object {$w=$_ -split ' ';$rows[[int]$w[0]]=$w}
    $rows
}
try{
    $games='d3d11','vk','gl' | ForEach-Object {Start-Game $_ 'first' 345}
    $games | ForEach-Object {$null=$_.process.WaitForExit(40000)}
    foreach($r in $games){
        $rows=Read-Game $r
        $a=$rows[20];$b=$rows[140];$c=$rows[340]
        if($a[5] -ne '5' -or $a[6] -ne '0' -or $a[7] -ne 'W'){throw "$($r.name) starts at $a"}
        if($b[5] -ne '3' -or $b[6] -ne '1' -or [math]::Abs([double]$b[4]-1.57) -gt .01 -or [math]::Abs([double]$b[3]-5) -gt .1 -or [double]$b[1] -lt 5){throw "$($r.name) did not go to the cave: $b"}
        if($rows[220][7] -ne 'I'){throw "$($r.name) did not change the key: $($rows[220])"}
        if($c[5] -ne '5' -or $c[6] -ne '1'){throw "$($r.name) did not go back with the new key: $c"}
        if($a[8] -ne '0' -or $b[8] -ne '0' -or $c[8] -ne '1'){throw "$($r.name): the gate that vanished when the player left is there again: $c"}
    }
    # After a restart the player stands where the game ended, with the kept value. Then New game in the menu.
    $ends=@{}
    $games=foreach($r in $games){
        $api=$r.name.Split(' ')[0]
        $ends[$api]=[IO.File]::ReadAllLines("$($r.cwd)/Progress.txt")
        if($ends[$api][1] -notmatch '"game.level"' -or $ends[$api][-1] -ne 'END'){throw "$api did not save: $($ends[$api][1])"}
        if($api -eq 'vk'){Copy-Item "$($r.cwd)/Progress.txt" "$root/kept.txt"}
        Start-Game $api 'on' 701
    }
    $games | ForEach-Object {$null=$_.process.WaitForExit(40000)}
    foreach($r in $games){
        $rows=Read-Game $r
        $feet=$ends[$r.name.Split(' ')[0]][2] -split ' '
        $a=$rows[20];$n=$rows[400]
        if([math]::Abs([double]$a[1]-[double]$feet[0]) -gt .05 -or [math]::Abs([double]$a[3]-[double]$feet[2]) -gt .05 -or $a[6] -ne '1'){throw "$($r.name) did not go on at $feet : $a"}
        if([math]::Abs([double]$a[3]+6) -lt .3){throw "$($r.name) ended at the start, so this shows nothing"}
        if([math]::Abs([double]$n[1]) -gt .05 -or [math]::Abs([double]$n[3]+6) -gt .05 -or $n[6] -ne '0'){throw "New game did nothing in $($r.name): $n"}
        # The second saved game begins at the start and walks. Then the first one goes on where it was.
        $one=$rows[500];$two=$rows[520];$walked=$rows[600];$back=$rows[700]
        if([double]$one[3] -lt -5.8 -or [math]::Abs([double]$two[3]+6) -gt .05 -or [double]$walked[3] -lt [double]$one[3]+1 -or [math]::Abs([double]$back[3]-[double]$one[3]) -gt .05){throw "Saved games in $($r.name): $one / $two / $walked / $back"}
        $files=foreach($f in 'Progress.txt','Progress 2.txt'){[IO.File]::ReadAllLines("$($r.cwd)/$f")[1] -replace '^"\d+" '}
        if("$files" -ne '"game.level" "level1.level"'){throw "Files of saved games in $($r.name): $files"}
        $set=Get-Content "$($r.cwd)/Settings.txt" -Raw
        if($set -notmatch 'sound 0\.(49|5)' -or $set -notmatch 'quality 0' -or $set -notmatch 'sync 0' -or $set -notmatch 'textures 2' -or $set -notmatch 'graphics.bloom 3' -or $set -notmatch 'api 1'){throw "$($r.name) did not save the settings: $set"}
    }
    # A damaged file is set aside. A game with other levels begins at the start, with the kept value.
    Set-Content "$root/d3d11/Progress.txt" ((Get-Content "$root/kept.txt" -Raw).Substring(0,200))
    [IO.File]::WriteAllText("$root/vk/Progress.txt",([IO.File]::ReadAllText("$root/kept.txt") -replace '(?<=^PROGRESS1\s+)"\d+"','"1"'))
    $cut=Start-Game 'd3d11' 'cut' 60; $new=Start-Game 'vk' 'new' 60
    $cut,$new | ForEach-Object {$null=$_.process.WaitForExit(40000)}
    $c=(Read-Game $cut)[20];$n=(Read-Game $new)[20]
    if($c[3] -ne '-6' -or $c[6] -ne '0' -or !(Test-Path "$root/d3d11/Progress.txt.broken")){throw "A damaged file: $c"}
    if($n[3] -ne '-6' -or $n[6] -ne '1'){throw "Other levels: $n"}
    # The saved game that was played last goes on.
    [IO.File]::WriteAllText("$root/gl/Progress 2.txt",(Get-Content "$root/kept.txt" -Raw))
    (Get-Item "$root/gl/Progress 2.txt").LastWriteTime=(Get-Date).AddMinutes(1)
    $l=(Read-Game (Start-Game 'gl' 'last' 60))[20];$feet=[IO.File]::ReadAllLines("$root/kept.txt")[2] -split ' '
    if([math]::Abs([double]$l[3]-[double]$feet[2]) -gt .05 -or $l[6] -ne '1'){throw "The last saved game did not go on: $l"}
    # The key stays after a restart, so W does nothing. A broken file gives the default keys.
    Set-Content "$root/vk/Controls.txt" 'jump Banana'
    $again=Start-Game 'd3d11' 'again' 400 ''; $broken=Start-Game 'vk' 'broken' 400 ''
    $again,$broken | ForEach-Object {$null=$_.process.WaitForExit(40000)}
    $rows=Read-Game $again
    if($rows[20][7] -ne 'I' -or $rows[140][5] -ne '5' -or [math]::Abs([double]$rows[140][3]+6) -gt .1){throw "The new key did not stay: $($rows[140])"}
    if((Read-Game $broken)[20][7] -ne 'W'){throw 'A broken controls file did not give the default keys'}
}finally{
    Remove-Item -LiteralPath $away -Recurse -Force
}
'Exits in AQUA, Stop, saving, an export with two levels from the startup scene, a missing start, a remembered channel, a changed key that stays after a restart, a broken controls file, going on after a restart, New game, two saved games, damaged progress, progress of other levels, the settings menu and the icon passed on Direct3D 11, Vulkan and OpenGL'
