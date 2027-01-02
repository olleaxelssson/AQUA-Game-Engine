# Add a reusable HUD from the hierarchy, persist its bindings, then play the saved scene.
. "$PSScriptRoot/Testing.ps1"
$limit=120
New-Home $root -Export
Write-Game "$root/Game" @(
    (Format-Object Ground '0 -0.5 0' '40 1 40' -Body 1),
    (Format-Object 'Player start' '0 1 -3' -Visible 0 -Cast 0),
    (Format-Object Box '0 0.5 2')
)
Invoke-Aqua hud '--project Game' -Clicks 'right:below the rows|Game screen|+ Gameplay HUD|-' -Then 90,'save' -Frame 120
Assert-File "$root/Game/Levels/Room.level" 'Gameplay HUD','RadialMeter','Crosshair','filled_by','stamina','health','\{score\}'
Invoke-Aqua playing '--project Game' -Commands 'play' -Frame 90
Invoke-Aqua export '--project Game' -Commands 'export "../out/Hud" "Hud"' -Frame 80
Wait-Runs (Start-Game hudGame "$root/out/Hud/Hud.exe" '' -Frame 90)
"Gameplay HUD created, saved, reopened and exported"
