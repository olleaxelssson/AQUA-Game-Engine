# Makes a surface with the mouse in the Surface window, gives it to an object, and exports a game that shows it.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0.1 -4' -Visible 0),(Format-Object Crate '0 1.5 1' '2 2 2' 1 -Color '0.8 0.5 0.3')
# A new surface for the crate: noise (box 5) makes the holes, a changing number (box 6) the color. A line that makes a ring is refused.
$clicks='tools|surface|new surface|surface show all|surface + Box|box noise|surface show all|line:surface out 5 1>surface in 1 6|surface undo|surface redo|surface + Box|box dial|line:surface out 6 1>surface in 4 2|surface box 4|surface choice|choice 1|surface show all|line:surface out 4 1>surface in 4 1|surface box 5|slide:surface value 2|surface undo|surface box 6|surface name|key:ctrl+A|type:Heat|surface show all'
Wait-Runs (Start-Aqua run -Game "$root/Game" -Commands 'select Crate' -Clicks $clicks -Then 300,'save' -Frame 700) -Seconds 90
$game="$root/run/Game"
Assert-File "$game/Materials/Crate.surface" '^box 1 .*surface 0 "" 7( 0 0 \S+ \S+ \S+){3} 4 0 \S+ \S+ \S+ 0 0 \S+ \S+ \S+ 5 0 ', # The holes and the glow.
    '^box 4 .*math 0 "" 2 2 0 \S+ \S+ \S+ 6 0 ','^box 6 .*dial 0 "Heat"'
Assert-File "$game/Levels/Room.level" 'graph "../Materials/Crate.surface"'
Assert-File "$root/run/Studio.log" 'Made the surface Crate.surface' 'cannot be made'
$null=Invoke-Build $game "$root/Out"
Wait-Runs (Start-Game shown "$root/Out/Room.exe" -Frame 60 -Folder "$root/Out")
Get-ChildItem "$root/Out" -Filter *.log | ForEach-Object {Assert-File $_.FullName $null 'does not show'}
'Surface checks passed: window, ring, undo, export'
