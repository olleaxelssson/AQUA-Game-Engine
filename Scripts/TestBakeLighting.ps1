# Exercise the editor controls and the persisted probe file in a temporary project.
. "$PSScriptRoot/Testing.ps1"
$limit=150
New-Home $root -Export
Write-Game "$root/Game" @(
    (Format-Object Floor '0 -0.5 0' '6 1 6' -Body 1),
    (Format-Object 'Player start' '0 1 -2' -Visible 0 -Cast 0),
    (Format-Object Wall '0 1.5 2.5' '6 3 1' -Color '0.9 0.1 0.05'),
    (Format-Object Box '0 0.5 0')
)
New-Item -ItemType Directory "$root/Game/Assets" | Out-Null
$bytes=[Text.Encoding]::ASCII.GetBytes("P6`n4 4`n255`n")+[byte[]](@(210,115,40,55,90,150)*8)
[IO.File]::WriteAllBytes("$root/Game/Assets/Tile.ppm",$bytes)
Invoke-Aqua bake '--project Game --grid' -Clicks 'Bake Lighting|Temporal render scale|67%' -Then 180,'save' -Frame 215
Assert-File "$root/Game/Levels/Room.level" 'Baked scene lighting','\.aqualight','RoomLight'
Assert-File "$root/Studio.log" 'Rendered preview Tile.ppm' 'Using live lighting for|Lighting bake:'
$files=@(Get-ChildItem "$root/Game/Levels/Lighting/*.aqualight")
if($files.Count -ne 1 -or $files[0].Length -le 20){throw 'Expected one non-empty probe file'}
if ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($files[0].FullName),0,8) -ne 'AQUAGI03'){throw 'Expected packed UV charts'}
Invoke-Aqua reopen '--project Game' -Frame 90 -Then 60,'export out Baked'
& "$PSScriptRoot/Unpack.ps1" "$root/Game/out/data.pack" "$root/unpacked"
$packed = @(Get-ChildItem "$root/unpacked" -Recurse -Filter *.aqualight)
if ($packed.Count -ne 1 -or (Get-FileHash $packed[0].FullName).Hash -ne (Get-FileHash $files[0].FullName).Hash) {throw 'Bake missing from export'}
Assert-File "$root/Studio.log" 'Direct3D 12|D3D12|Studio' 'Using live lighting for|No light in a room'
"Lighting bake, scale selector, texture preview reload and export passed"
