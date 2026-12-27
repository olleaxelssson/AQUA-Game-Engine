# Makes an effect with the mouse in the Effect window: a curve with a handle, a color, a part that the end of another makes, a light and a sound.
# Undo, one of the engine that becomes the project's own, and an exported game that plays both.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
Write-Game $game (Format-Object Floor '0 -0.5 0' '40 1 40' 1 -Color '0.2 0.2 0.2'),(Format-Object 'Player start' '0 0 -6' -Visible 0)
$first='tools|effect|new effect|new effect Empty|below|curve 0.5 0.75|line:curve handle>curve 0.75 0.25|effect colors'
$parts='effect + Part|new Particles|part name|text: B|effect made by|by Part|effect + Part|new Light|effect + Part|new Sound|effect Sound|choose Coin'
Wait-Runs @((Start-Aqua made -Game $game -Commands 'goto 0 0 0' -Clicks "$first|part name|ctrl:effect rate|type:60|ctrl:effect size|type:0.6|$parts|effect use|Save"),
    (Start-Aqua undone -Game $game -Commands 'goto 0 0 0' -Clicks "$first|effect undo|effect undo|effect undo"),
    (Start-Aqua boom -Game $game -Commands 'goto 0 0 0','effect @Boom' -Clicks 'tools|effect|effect own|part Tails|delete part|part Smoke|effect color 0|effect mix|effect play|effect time 0.25|Save'))
$text=Get-Content "$root/made/Game/Effects/Effect.effect" -Raw
Assert-File "$root/made/Game/Effects/Effect.effect" '^part particles point effect -1 "Part"','^  rate 60$','^  size 0\.6$','^  sizes 3  0 1 -  0\.5 0\.7\d* -?\d\S*  1 1 -$','^  colors 2 ',
    '^part particles point end 0 "Particles.*"','^part light point effect -1 "Light"','^part sound point effect -1 "Sound" "@Coin"'
Assert-File "$root/undone/Game/Effects/Effect.effect" '^part particles point effect -1 "Part"' '^  sizes'
Assert-File "$root/boom/Game/Effects/Boom.effect" '"Pieces"','^  colors 9 ' '"Tails"'
Assert-File "$root/made/Game/Levels/Room.level" ' Effect ','Effects/Effect.effect'
Assert-File "$root/boom/Game/Levels/Room.level" ' Effect ','Effects/Boom.effect'
foreach($run in 'made','undone','boom'){Assert-File "$root/$run/Studio.log" $null ' error .*',' warning .*not run'}
Wait-Runs @(foreach($run in 'made','boom'){Start-Build "$root/$run/Game" "$root/$run/Out" ''})
Wait-Runs @(foreach($run in 'made','boom'){foreach($frame in 2,40){Start-Game "$run-$frame" "$root/$run/Out/Room.exe" -Frame $frame}})
foreach($run in 'made','boom'){
    $moved=[Picture]::Changed("$root/$run-2/picture.tga","$root/$run-40/picture.tga",300,980,100,600)
    "The effect $run changes $moved pixels in the game"
    if($moved -lt 3000){throw "The game does not show the effect $run"}
}
'Effect checks passed: window, curve, colors, a mix without grey, parts, undo, one of the engine, export'
