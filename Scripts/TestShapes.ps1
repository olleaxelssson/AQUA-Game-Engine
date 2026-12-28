# A shape by hand in AQUA: with the mouse, a box becomes a small house with a roof, a room and a roof material. Undo takes steps back, a saved
# level has the house, it is saved as a GLB, one walks into it in AQUA, and the player of the exported game walks into it and stops at its back wall.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Floor '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0 -7'),(Format-Object House '0 2 0' '6 4 8' 1) 'COMPONENTS 1','2 HandShape 0'
$roof='shape Edges|edge 1-5|shape Cut ring|shape Edges|edge 8-11|line:shape up>shape higher'
$room='shape Faces|face 4|ctrl:face 6|ctrl:shape step|type:0.3|shape Inset|ctrl:shape step|type:-7|shape Pull out'
$paint='face 3|ctrl:face 9|shape material|shape new material'
Wait-Runs @((Start-Aqua house -Game "$root/Game" -Commands 'select House','shape edit','goto -7 6 -11' -Clicks "$roof|$room|$paint|shape Done|Save"),
    (Start-Aqua undone -Game "$root/Game" -Commands 'select House','shape edit','goto -7 6 -11' -Clicks "$roof|key:ctrl+Z|key:ctrl+Z|shape Done|Save"))
$game="$root/house/Game"
Assert-File "$game/Levels/Room.level" 'Material 1','p 0 0\.8[5-9]\d* '
if((Read-Text "$root/undone/Game/Levels/Room.level") -match 'p \S+ \S+ \S+ f'){throw 'Undo left a changed shape'}
Wait-Runs @((Start-Aqua inside -Game $game -Commands 'select House','shape edit','shape faces all','shape done','glb House.glb','stl House.stl','walk' -Clicks (@('key:W')*16 -join '|')),
    (Start-Build $game "$root/Out" ''))
# A box becomes round: 6 faces, then 24, then 96.
# Soften keeps the edges, which all have 90 degrees: the same faces, but still a box.
Wait-Runs @(foreach($way in 'Round','Soften'){Start-Aqua $way.ToLower() -Game "$root/Game" -Commands 'select House','shape edit','goto -7 6 -11' -Clicks "shape Faces|shape $way|-|shape $way|-|shape Done|Save"})
$soft=Read-Text "$root/soften/Game/Levels/Room.level"
if(($soft -split 'f 0 0 ').Count -ne 97 -or $soft -notmatch 'p -0\.5 -0\.5 -0\.5 '){throw 'The softer box has other faces or lost its corners'}
if(((Read-Text "$root/round/Game/Levels/Room.level") -split 'f 0 1 ').Count -ne 97){throw 'The box did not get 96 round faces'}
foreach($run in 'house','undone','inside'){Assert-File "$root/$run/Studio.log" $null ' error .*'}
Assert-File "$root/inside/Studio.log" 'Saved House.glb','Saved House.stl, 6000 x 8000 x \d+ mm'
Wait-Runs (Start-Game walks "$root/Out/Room.exe" '--ui-test' -Frame 165)
$feet=[regex]::Matches((Read-Text "$root/walks/player.log"),'(?m)^160 \S+ (\S+) (\S+)')[0].Groups
if([Math]::Abs([double]$feet[1].Value-.3) -gt .02 -or [double]$feet[2].Value -lt -4){throw "The player is not in the house: $($feet[0].Value)"}
# Its back wall lies in the shade.
$wall=(New-Object Picture "$root/inside/inside.tga").At(610,280,1)
if($wall -gt 110){throw "One did not walk into the house in AQUA: $wall"}
'Shapes by hand passed'
