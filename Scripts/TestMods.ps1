# Exports a game, then a patch and a mod for it, and plays both with keys. It reads what the game says to know what it shows.
. "$PSScriptRoot/Testing.ps1"
Add-Type -AssemblyName System.Drawing
# A room with a door that has a hint, and a floor of one color.
function Write-Room($game,$words,$floor,$color,$level='Room'){
    New-Item (Split-Path $floor) -ItemType Directory -Force | Out-Null
    $picture=[Drawing.Bitmap]::new(64,64)
    $paint=[Drawing.Graphics]::FromImage($picture);$paint.Clear([Drawing.Color]::$color);$paint.Dispose()
    $picture.Save($floor,[Drawing.Imaging.ImageFormat]::Png);$picture.Dispose()
    $rows=(Format-Object Ground '0 -0.5 0' '40 1 40' 1 -Texture $(if($level -eq 'Room'){'../floor.png'}) -Color '1 1 1'),(Format-Object 'Player start' '0 0.1 -6' -Visible 0),(Format-Object Door '0 0.5 -5')
    Write-Game $game $rows "COMPONENTS 1`n2 Press 1 distance 5`nTEXTS 1`n2 0 `"$words`"" $level
}
# Plays with keys, prints what the game said, and wants some words and not others.
function Confirm-Said($game,$press,$picture,$words,$not){
    Remove-Item "$root/run/speech.log","$root/run/Settings.txt" -ErrorAction Ignore
    Wait-Runs (Start-Game $picture "$root/$game/Room.exe" "--speech-log --press `"$press`"" -Frame 400 -Folder "$root/run")
    Copy-Item "$root/run/picture.tga" "$root/$picture.tga"
    Get-Content "$root/run/speech.log"
    Assert-File "$root/run/speech.log" $words $not
}
New-Item "$root/run/Mods" -ItemType Directory -Force | Out-Null
Write-Room "$root/Game" 'Open the door' "$root/Game/floor.png" Red
Add-Content "$root/Game/Game.aqua-proj" 'mods'
$null=Invoke-Build "$root/Game" "$root/Out"
# The patch: one picture and one level.
Write-Room "$root/Game" 'Open the window' "$root/Game/floor.png" Green
Add-Content "$root/Game/Game.aqua-proj" 'mods'
$null=Invoke-Build "$root/Game" "$root/Out/Room 2.patch" "--no-play --patch `"$root/Out`""
$patch=(Get-Item "$root/Out/Room 2.patch").Length;$whole=(Get-ChildItem "$root/Out" -Recurse -File -Exclude *.patch | Measure-Object Length -Sum).Sum;$pack=(Get-Item "$root/Out/data.pack").Length
"The patch has $patch bytes, data.pack $pack and the whole game $whole"
if($patch -gt $pack/10){throw 'The patch is too large'}
Confirm-Said Out F2 patched 'Open the window' 'Open the door'
# The same picture as a new export has.
$null=Invoke-Build "$root/Game" "$root/New"
Confirm-Said New F2 fresh
if((Get-FileHash "$root/patched.tga").Hash -ne (Get-FileHash "$root/fresh.tga").Hash){'The two pictures are not the same to the last bit: look at them'}
# The mod: a level of its own, and another floor for the game.
Write-Room "$root/Hall" 'Ring the bell' "$root/Hall/Replace/floor.png" Blue Hall
$null=Invoke-Build "$root/Hall" "$root/run/Mods/hall.mod" '--no-play --mod "Old hall" --maker Somebody --about "A bell"'
[IO.File]::WriteAllBytes("$root/run/Mods/bad.mod",[IO.File]::ReadAllBytes("$root/run/Mods/hall.mod")[0..99])
$menu='F2|Esc|Down|Down|Down|Enter' # Resume, Controls, Settings, Mods.
Confirm-Said Out "$menu|Down|Enter|Up" off 'Start the game again','(?-i)^On$','damaged.*bad\.mod' # The mod is on, and the damaged one is in the list.
Assert-File "$root/run/Mods.txt" 'on "hall.mod"'
Confirm-Said Out "$menu|Down|Down|Enter|Enter" mod 'Ring the bell'
Confirm-Said Out F2 floor
if((Get-FileHash "$root/patched.tga").Hash -eq (Get-FileHash "$root/floor.tga").Hash){throw 'The mod does not change the floor'}
# What is wrong is refused with a message.
$bad=[IO.File]::ReadAllBytes("$root/Out/Room 2.patch");$bad[500]=$bad[500] -bxor 1;[IO.File]::WriteAllBytes("$root/Out/Room 2.patch",$bad)
Confirm-Said Out F2 damaged 'Open the door' 'Open the window'
'Patches and mods work'
