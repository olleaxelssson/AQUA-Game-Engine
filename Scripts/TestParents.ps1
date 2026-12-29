# Objects get other parents by dragging, with the menu and with commands. They stay where they are, also after undo, save and reload.
# AQUA and an exported game must show the same scene after the parents and children have moved.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
Write-Game $game (Format-Object Ground '0 -0.5 0' '40 1 40' 1 -Color '0.35 0.4 0.37'),(Format-Object Cup '1 2.5 1' -Turn '0 0.3 0' -Color '0.9 0.2 0.15'),
    (Format-Object Arm '1.2 3.3 0.4' '2.2 0.3 0.3' -Turn '0 0.8 0' -Color '0.15 0.4 0.9'),(Format-Object Table -Model '' -Size '1.5 1.5 1.5' -Turn '0 0.5 0'),
    (Format-Object Top '0 1 0' '2 0.2 2' -Color '0.6 0.45 0.25' -Parent 3),(Format-Object 'Player start' '0 0.1 -9' -Visible 0) "COMPONENTS 2`n1 Move 3 x 1 seconds 0.5 wait 1000`n3 Move 3 x -2.5 seconds 0.5 wait 1000"
Wait-Runs @((Start-Aqua drag '--ui-test --tree-check' -Frame 240 -Game $game),
    (Start-Aqua commands -Game $game -Commands 'select Cup','parent Table','select Arm','parent Cup','parent none','undo','undo','redo','select Table','parent Arm','select Ground','parent Table','save'),
    (Start-Aqua exportapart -Game $game -Commands 'export "../out/Room" "Room"'),(Start-Aqua child -Game $game -Clicks 'right:row:3|3D object|+ Box|Save'))
foreach($run in 'drag','commands'){ # The parent of each object, by name.
    $rows=@(Get-Content "$root/$run/Game/Levels/Room.level" | Select-Object -Skip 1 -First 6 | ForEach-Object {,($_ -split '"',7)})
    $cup,$arm,$top=foreach($name in 'Cup','Arm','Top'){$parent=[int]($rows | Where-Object {$_[1] -eq $name})[6].Trim().Split(' ')[20];if($parent -lt 0){'none'}else{$rows[$parent][1]}}
    if($cup -ne 'Table' -or $arm -ne 'Cup' -or $top -ne 'Table'){throw "$run`: cup in $cup, arm in $arm, top in $top"}
}
# The menu of an object adds inside it: at its place, and 1 m wide although the table is 1.5 times as large.
Assert-File "$root/child/Game/Levels/Room.level" '^"Box" "@box" "" 0 0 0 0 0 0 0\.6666\d* 0\.6666\d* 0\.6666\d* .* 1 1 3 ""'
Assert-File "$root/commands/Studio.log" 'cannot be inside itself: Table','physics body cannot have a parent'
# The scene that dragging made is opened again, played, and exported.
$nested="$root/drag/Game"
$at='goto 0 1.7 -9','turn 0'
Wait-Runs @((Start-Aqua before -Game $game -Commands $at),(Start-Aqua after -Game $nested -Commands $at),
    (Start-Aqua play -Game $nested -Commands ($at+'walk') -Frame 200),(Start-Aqua export -Game $nested -Commands 'export "../out/Room" "Room"'))
Wait-Runs @(foreach($api in $apis){Start-Game "game-$api" "$root/export/out/Room/Room.exe" -Frame 200 -Api $api};Start-Game apart "$root/exportapart/out/Room/Room.exe" -Frame 200)
$before,$after,$view=foreach($run in 'before','after','play'){,[Picture]::Middle("$root/$run/$run.tga",280,134,692,298)} # The 3D view of AQUA.
$d3d11,$vk,$gl,$single=foreach($run in 'game-d3d11','game-vk','game-gl','apart'){,[Picture]::Middle("$root/$run/picture.tga")}
$still=[Picture]::Differ($before,$after)
$play,$vk,$gl,$apart=foreach($other in $view,$vk,$gl,$single){[Picture]::Differ($d3d11,$other)}
$numbers='unchanged by new parents {0:n2}, AQUA and game {1:n2}, Vulkan {2:n2}, OpenGL {3:n2}, without parents {4:n2}' -f $still,$play,$vk,$gl,$apart
if($still -gt .5 -or $play*2 -gt $apart -or $vk -gt .5 -or $gl -gt .5){throw "The pictures do not agree: $numbers"}
"Parents by dragging, menu and commands, a new child, undo, reload, play and export passed. Differences, 0 to 255: $numbers"
