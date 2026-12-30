# "Powered by AQUA": an exported game shows it for two seconds when it starts, then fades to the level. Other tests do not wait for it.
. "$PSScriptRoot/Testing.ps1"
New-Home $root -Export
Write-Game "$root/Game" (Format-Object Floor '0 -0.5 0' '30 1 30' 1),(Format-Object 'Player start' '0 0 -6' -Body 1)
Invoke-Aqua export '--project Game --open Levels/Room.level' -Commands 'export "../out/Room" "Room"' -Frame 60
$frames=@{first=1;shows=60;fades=138;over=200} # At 60 frames a second.
$runs=foreach($api in $apis){
    foreach($name in $frames.Keys){Start-Game "$api-$name" "$root/out/Room/Room.exe" '--brand --fixed-fps 60' $frames[$name] $api}
    Start-Game "$api-thread" "$root/out/Room/Room.exe" '--brand --fixed-fps 0' 1 $api # In real time another thread reads the level.
    Start-Game "$api-without" "$root/out/Room/Room.exe" '--fixed-fps 60' 60 $api
}
Wait-Runs $runs
# The color at a part of the picture: red, green, blue.
function Get-Color($name,$x,$y){
    $bytes=[IO.File]::ReadAllBytes("$root/$name/picture.tga")
    $w=[BitConverter]::ToUInt16($bytes,12);$h=[BitConverter]::ToUInt16($bytes,14)
    $row=[int]($y*$h);if(!($bytes[17] -band 32)){$row=$h-1-$row}
    $at=18+$bytes[0]+($row*$w+[int]($x*$w))*($bytes[16]/8)
    $bytes[$at+2],$bytes[$at+1],$bytes[$at]
}
function Test-Color($name,$x,$y,$color){
    $c=Get-Color $name $x $y
    !(0..2 | Where-Object {!(Test-Near $c[$_] $color[$_] 3)})
}
$ground=9,23,26;$paper=255,248,234
foreach($api in $apis){
    foreach($name in 'first','shows','thread'){
        if(!(Test-Color "$api-$name" .02 .02 $ground)){throw "$api, ${name}: the ground is $(Get-Color "$api-$name" .02 .02)"}
        if(!(Test-Color "$api-$name" .5 .26 $paper)){throw "$api, ${name}: the mark is $(Get-Color "$api-$name" .5 .26)"}
        if(!(Test-Color "$api-$name" .5 .33 $ground)){throw "$api, ${name}: the mark has no hole: $(Get-Color "$api-$name" .5 .33)"}
    }
    foreach($name in 'fades','over','without'){if(Test-Color "$api-$name" .5 .02 $ground){throw "$api, ${name}: the level does not show"}}
}
Write-Output 'Powered by AQUA passed'
