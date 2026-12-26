# Ground of cells in AQUA: it is added, dug and painted with commands and with the brush in the view, undo takes a stroke back, a saved level
# has the same ground, and the player of the exported game digs a hole with the left mouse button.
. "$PSScriptRoot/Testing.ps1"
# A cliff of 24 m, whose front is 3 m before the player. Below its top all is red.
Write-Game "$root/Game" (Format-Object Floor '0 -0.5 0' '30 1 8' 1),(Format-Object 'Player start'),(Format-Object Ground '0 0 15' '24 12 24' 1),(Format-Object 'Below the top' -Color '1 0 0' -Parent 2) `
    'COMPONENTS 3','0 DigComponent 2 radius 1.5 reach 8','2 Voxels 3 ground 1 hills 0 cell 0.5','3 Voxels 1 part 1'
Invoke-Aqua brush -Game "$root/Game" -Commands 'select "Below the top"','dig dig 6 2 3 1.5','dig fill 6 2 3 1 4','dig paint 0 4 3 2 3','undo','voxels blocks 1 8 8 8','undo','select Ground','save','goto 0 2 -8' -Clicks 'tools|terrain|voxels Dig|view|Save' -Frame 90
$cells=[regex]::Matches((Read-Text "$root/brush/Studio.log"),'([\d.]+) m3 changed') | ForEach-Object {[double]$_.Groups[1].Value}
if($cells.Count -ne 3 -or $cells[0] -lt 5 -or $cells[1] -lt 2){throw "Wrong amounts: $cells"}
$game="$root/brush/Game"
Assert-File "$game/Levels/Room.level" 'Voxels','48 24 48 '
Invoke-Aqua again -Game $game -Commands 'select Ground','play','step 30','stop'
foreach($run in 'brush','again'){Assert-File "$root/$run/Studio.log" $null ' error .*'}
$null=Invoke-Build $game "$root/Out" ''
Wait-Runs @((Start-Game still "$root/Out/Room.exe" -Frame 200),(Start-Game digs "$root/Out/Room.exe" '--press "0.5,0.5|0.5,0.5|0.5,0.5"' -Frame 200))
$still,$digs=foreach($run in 'still','digs'){[Picture]::Mostly("$root/$run/picture.tga",2)}
"Red in the picture of the game before and after digging: $still $digs"
if($still -eq $digs){throw 'Digging in the game changed nothing'}
'Voxels passed'
