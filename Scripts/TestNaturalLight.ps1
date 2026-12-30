# Natural light: the command, its limits, undo, save, play and stop, and an exported game on each graphics API. A wide roof holds back the sky only
# with it, and a level without it does not change.
. "$PSScriptRoot/Testing.ps1"
$stone=@{Body=1;Color='0.7 0.7 0.7'}
$rows=(Format-Object 'Player start' '0 0.1 0'),(Format-Object Ground '0 -0.5 0' '80 1 80' @stone),(Format-Object Roof '0 4 6' '30 0.4 24' @stone),
    (Format-Object Left '-14 2 6' '0.4 4 24' @stone),(Format-Object Right '14 2 6' '0.4 4 24' @stone)
Write-Game "$root/Game" $rows @() Shelter
$view='goto 0 1.7 -4','turn 0'
$on=Start-Aqua on -Game "$root/Game" -Level Shelter -Commands ($view+'natural_light 32','save','export "../out/On" "On"') -Then 260,'play' -Frame 330
$off=Start-Aqua off -Game "$root/Game" -Level Shelter -Commands ($view+'natural_light 32','undo','save','export "../out/Off" "Off"') -Frame 330
$bad=Start-Aqua bad -Game "$root/Game" -Level Shelter -Commands 'natural_light 24','natural_light 3' -Then 60,'play' -Frame 80
$stop=Start-Aqua stop -Game "$root/Game" -Level Shelter -Commands 'natural_light 24','play' -Then 90,'stop','save' -Frame 120
Wait-Runs $on,$off,$bad,$stop
Assert-File "$root/on/Game/Levels/Shelter.level" '^NATURAL 32$'
Assert-File "$root/off/Game/Levels/Shelter.level" $null 'NATURAL'
Assert-File "$root/stop/Game/Levels/Shelter.level" '^NATURAL 24$'
Assert-File "$root/bad/Studio.log" 'Natural light goes from 8 to 200 meters'
$runs=foreach($api in $apis){Start-Game "on-$api" "$root/on/out/On/On.exe" -Frame 300 -Api $api;Start-Game "off-$api" "$root/off/out/Off/Off.exe" -Frame 300 -Api $api}
Wait-Runs $runs
foreach($api in $apis){
    # The blue of the sky on the floor, and the light that comes up from the sunny ground to the roof.
    $floor,$roof=foreach($part in @(.8,0),@(.15,1)){
        ,@(foreach($side in 'on','off'){$p=[Picture]::new("$root/$side-$api/picture.tga");$p.At($p.Width/2,[int]($p.Height*$part[0]),$part[1])})
    }
    if($floor[0] -gt $floor[1]*.9){throw "$api has the whole sky on the floor under the roof: $floor"}
    if($roof[0] -lt $roof[1]*1.3){throw "$api has no light from the ground on the roof: $roof"}
    "$api, with and without: blue on the floor $floor, green on the roof $roof"
}
'Natural light checks passed'
