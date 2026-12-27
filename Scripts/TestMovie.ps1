# A person plays a room with a sound, and AQUA makes a movie of that play. The movie must have pictures and sound.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '1.3 0.1 -6') "SOUNDS 1`n0 `"../hum.wav`" 0 1 1 1 0"
Copy-Item "$EngineRoot/Runtime/assets/hum.wav" "$root/Game"
New-Home $root -Export # A movie needs the player.
Invoke-Aqua record '--project Game' -Commands 'playtest record' -Then 150,'playtest stop' -Frame 200
Invoke-Aqua movie '--project Game' -Commands 'movie 2 Play' -Frame 30
Invoke-Aqua gif '--project Game' -Commands 'movie 1 gif' -Frame 30
$movie=[IO.File]::ReadAllBytes("$root/Game/Movies/Play.mp4")
$text=[Text.Encoding]::GetEncoding(28591).GetString($movie)
foreach($part in 'moov','avc1','mp4a'){if(!$text.Contains($part)){throw "The movie has no $part"}}
if($movie.Length -lt 20000){throw "The movie has only $($movie.Length) bytes"}
"A movie of 2 s: $([Math]::Round($movie.Length/1MB,2)) MB"
# The GIF, as Windows reads it: 20 pictures of 1/20 s, half as wide as the movie, with colors that look like the picture of the scene.
Add-Type -AssemblyName System.Drawing
$gif=[Drawing.Image]::FromFile((Get-Item "$root/Game/Movies/Room.gif").FullName)
$time=[Drawing.Imaging.FrameDimension]::new($gif.FrameDimensionsList[0])
$count=$gif.GetFrameCount($time)
$delay=[BitConverter]::ToInt32($gif.GetPropertyItem(0x5100).Value,0)
$null=$gif.SelectActiveFrame($time,$count-1)
$colors=[Collections.Generic.HashSet[int]]::new()
$still=[Drawing.Bitmap]::new($gif)
for($y=0;$y -lt $still.Height;$y+=4){for($x=0;$x -lt $still.Width;$x+=4){$null=$colors.Add($still.GetPixel($x,$y).ToArgb())}}
$still.Save("$root/gif.png")
"A GIF of $count pictures, $($gif.Width) x $($gif.Height), $delay/100 s each, $($colors.Count) colors"
if($count -ne 20 -or $delay -ne 5 -or $gif.Width -gt 640 -or $colors.Count -lt 30){throw 'The GIF is wrong'}
$gif.Dispose();$still.Dispose()
