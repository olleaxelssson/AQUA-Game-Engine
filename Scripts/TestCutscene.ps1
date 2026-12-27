# An exported game that begins with a cutscene and is then played from behind a character, and the evening of Day in AQUA while nothing plays.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root -Export
$scene="$root/scene.level"
Write-Level $scene (Format-Object Floor '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0.1 0' -Model ''),(Format-Object Post '2 1 6' '1 2 1' 1 -Color '0.8 0.2 0.1'),
    (Format-Object Film -Model ''),(Format-Object Sky -Model '')
# The game opens on a close view of the walker, who comes from the side. Its event turns on a channel.
Set-Content "$root/opening.sequence" "length 2`nshot 0 eye 3 1.3 3 look 0 0.9 3 fov 40`nmark 0 walker at 0 0 1.5 face 0 play walk`nmark 2 walker at 0 0 4 face 0 play walk`nsay 0 2 Tove Here we go [1] to the [color=blue]gate of the old castle, which is far away behind the hills, where nobody went before[/color] today.`nevent 1 9" -Encoding ascii
$open='--open scene.level'
Invoke-Aqua prepare $open -Commands 'spawn Runtime/assets/walker.glb','select walker','uncomponent Animate','component Avatar distance 3','component Walk pace 1','select Film','component Cutscene sequence opening.sequence','select Sky','component Day hour 21 minutes 0','save'
Assert-File $scene 'opening\.sequence'
$saved=(Read-Text $scene) -replace '("walker" "" "" 0) 1 0','$1 0 0'
[IO.File]::WriteAllText($scene,$saved)
# The evening shows while nothing plays, and a save keeps the sun of the scene.
Wait-Runs @((Start-Aqua evening $open -Commands 'air 1','select Floor','save'),(Start-Aqua day $open -Commands 'select Floor'),
    (Start-Aqua film $open -Commands 'select Floor','play'),(Start-Aqua export $open -Commands 'export out/Film Film'))
$evening=[Picture]::Changed("$root/evening.tga","$root/day.tga",300,860,130,420)
if($evening -lt 100000){throw "Day does not show in the editor: $evening pixels"}
if((Read-Text $scene).Split("`n")[0] -ne $saved.Split("`n")[0]){throw 'The hour of Day went into the saved scene'}
& "$PSScriptRoot/Unpack.ps1" "$root/out/Film/data.pack" "$root/unpacked"
if(!(Get-ChildItem "$root/unpacked" -Recurse -Filter opening.sequence)){throw 'The game has no cutscene'}
Wait-Runs @(foreach($api in $apis){foreach($part in @('film',20),@('behind',330)){Start-Game "$api-$($part[0])" "$root/out/Film/Film.exe" -Frame $part[1] -Api $api}})
foreach($api in $apis){
    $cut=[Picture]::Changed("$root/$api-film/picture.tga","$root/$api-behind/picture.tga",100,1180,60,660)
    "$api changed pixels from the cutscene to the view from behind: $cut"
    if($cut -lt 40000){throw "The cutscene does not give the view back on $api"}
    $blue=[Picture]::Mostly("$root/$api-film/picture.tga",0)-[Picture]::Mostly("$root/$api-behind/picture.tga",0)
    if($blue -lt 300){throw "The words of the line have no color on $api`: $blue pixels"}
}
"AQUA changed pixels from day to evening: $evening"
'A cutscene, a player seen from behind and the evening of Day in AQUA passed; the exported game passed on Direct3D 11, Vulkan and OpenGL'
