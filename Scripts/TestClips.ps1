# Clips by hand in AQUA: with the mouse, the sample character raises its arm at the second of three keys. The clip is saved beside the model. Undo,
# the other arm by Mirror, a copy of the walk with fewer keys, and a game of two characters that play the new clip: one with Clip, one with StateGraph.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
Write-Game $game (Format-Object Floor '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '1 0 -4'),
    (Format-Object Plate '5 0.1 0' '2 0.2 2' 1),(Format-Object Crate '5 0.7 0' '1 1 1' 2) 'COMPONENTS 1','2 Switch 1 channel 1'
New-Item -ItemType Directory -Force "$game/Models","$game/Animations" | Out-Null
Copy-Item "$PSScriptRoot/../Runtime/assets/walker.glb" "$game/Models"
Set-Content "$game/Animations/Hero.states" "states 1`nany 0 200`nstate 1 0 0 `"Hello`" `"hello`" 1 1 0" -Encoding ascii
$up='line:pose up>pose higher'
$raise="pose time 0.5|bone end r_fore|$up|$up|$up"
$new='goto 0 0 0','spawn Models/walker.glb','select walker','pose new hello','focus'
Wait-Runs @((Start-Aqua made -Game $game -Commands $new -Clicks "$raise|pose time 1|pose rest|pose key 1|Save"),
    (Start-Aqua undone -Game $game -Commands $new -Clicks "$raise|key:ctrl+Z|key:ctrl+Z|key:ctrl+Z|pose time 0.5|Save"),
    (Start-Aqua mirrored -Game $game -Commands $new -Clicks "$raise|pose mirror|Save"))
$own='Game/Models/walker.glb.clips'
Assert-File "$root/made/$own" '^CLIPS2 1$','^"hello" 1 2 1$','^"r_arm" 1 0 1 3 0 0\.5 1 ' '"l_arm"'
Assert-File "$root/undone/$own" '^"hello" 1 1 1$' '_arm"'
Assert-File "$root/mirrored/$own" '^"l_arm" 1 0 1 2 ' '"r_arm"'
$game="$root/made/Game"
Invoke-Aqua set -Game $game -Commands 'select walker','pose open walk','pose done','uncomponent Animate','component Clip clip 4 channel 1','rename Left','goto 2 0 0','spawn Models/walker.glb','select walker','uncomponent Animate','spawn Animations/Hero.states','goto 1 1 0','save'
$game="$root/set/Game"
Assert-File "$game/Levels/Room.level" ' Clip .*clip 4',' StateGraph ','Hero.states'
Assert-File "$game/Models/walker.glb.clips" '^CLIPS2 2$','^"walk_own" 1 \d+ 1$'
Wait-Runs @((Start-Aqua played -Game $game -Commands 'select Floor','outline 0','play'),(Start-Build $game "$root/Out" ''))
foreach($run in 'made','undone','mirrored','set','played'){Assert-File "$root/$run/Studio.log" $null ' error .*',' warning .*not run'}
Wait-Runs @(foreach($frame in 32,62){Start-Game "game-$frame" "$root/Out/Room.exe" -Frame $frame})
$moved=foreach($side in @(440,570),@(700,830)){[Picture]::Changed("$root/game-32/picture.tga","$root/game-62/picture.tga",$side[0],$side[1],330,500)}
"Changed pixels of the arm with Clip and with StateGraph: $moved"
if($moved[0] -lt 800 -or $moved[1] -lt 800){throw 'The clip does not play in the game'}
'Clips by hand passed'
