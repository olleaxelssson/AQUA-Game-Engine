# A person plays a room with a sound, and AQUA makes a movie of that play. The movie must have pictures and sound.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '1.3 0.1 -6') "SOUNDS 1`n0 `"../hum.wav`" 0 1 1 1 0"
Copy-Item "$EngineRoot/Runtime/assets/hum.wav" "$root/Game"
New-Home $root -Export # A movie needs the player.
Invoke-Aqua record '--project Game' -Commands 'playtest record' -Then 150,'playtest stop' -Frame 200
Invoke-Aqua movie '--project Game' -Commands 'movie 2 Play' -Frame 30
$movie=[IO.File]::ReadAllBytes("$root/Game/Movies/Play.mp4")
$text=[Text.Encoding]::GetEncoding(28591).GetString($movie)
foreach($part in 'moov','avc1','mp4a'){if(!$text.Contains($part)){throw "The movie has no $part"}}
if($movie.Length -lt 20000){throw "The movie has only $($movie.Length) bytes"}
"A movie of 2 s: $([Math]::Round($movie.Length/1MB,2)) MB"
