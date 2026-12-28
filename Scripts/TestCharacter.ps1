# Imports a character with bones, plays its clips in AQUA and on the cutscene timeline, and exports it as a game.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root -Export
# A floor, a camera that looks at the origin, the character, and a mark where the exported game starts.
$scene="$root/scene.level"
Write-Level $scene (Format-Object Floor '0 -0.5 0' '20 1 20' 1),(Format-Object 'Player start' '0 0.1 3' -Model '' -Turn '0 3.14159 0')
Set-Content "$root/act.sequence" "length 4`nshot 0 eye 3 1.2 0 look 0 1 0 fov 40`nmark 0 walker at 0 0 0 face 0 play idle`nmark 1 walker at 0 0 0 face 0 play idle`nmark 4 walker at 0 0 0 face 0 play walk" -Encoding ascii
$open='--open scene.level'
Invoke-Aqua prepare $open -Commands 'spawn Runtime/assets/walker.glb','select walker','save'
[IO.File]::WriteAllText($scene,((Read-Text $scene) -replace '("walker" "" "" 0) 1 0','$1 0 0'))
Assert-File $scene 'walker\.glb#pose1\.0','walker\.glb#pose1\.1',' Animate'
$look='cutscene act.sequence','cut_preview 1'
foreach($api in $apis){
    Wait-Runs @((Start-Aqua "$api-rest" $open -Api $api -Commands 'select Floor','outline 0'),
        (Start-Aqua "$api-idle" $open -Api $api -Commands 'select Floor','play'),
        (Start-Aqua "$api-walk" $open -Frame 75 -Api $api -Commands 'select walker','component Animate clip 1','select Floor','play'),
        (Start-Aqua "$api-cutidle" $open -Api $api -Commands ($look+'cut_time 0.5')),
        (Start-Aqua "$api-cutblend" $open -Api $api -Commands ($look+'cut_time 1.08')),
        (Start-Aqua "$api-cutwalk" $open -Api $api -Commands ($look+'cut_time 1.25')))
    $idle,$walk,$blend,$step=foreach($pair in @('rest','idle'),@('rest','walk'),@('cutidle','cutblend'),@('cutidle','cutwalk')){
        [Picture]::Changed("$root/$api-$($pair[0]).tga","$root/$api-$($pair[1]).tga",300,860,130,420)
    }
    "$api changed pixels: idle $idle, walk $walk, timeline blend $blend, timeline walk $step"
    if($walk -lt 150 -or $walk -lt $idle*2){throw "$api does not play the walk"}
    if($blend -lt 300 -or $step -lt $blend*1.5){throw "$api does not blend from idle to walk on the timeline"}
}
# The exported game finds the character, and its clip follows its movement.
Invoke-Aqua export $open -Commands 'select walker','uncomponent Animate','component Move x 2 y 0 seconds 2','component Walk pace 1','borrow Runtime/assets/walker.glb','select Floor','component PhotoMode','save','export out/Walk Walk'
& "$PSScriptRoot/Unpack.ps1" "$root/out/Walk/data.pack" "$root/unpacked"
# The clips are those of the other character.
foreach($need in 'walker.glb','walker.glb.clips'){if(!(Get-ChildItem "$root/unpacked" -Recurse -Filter $need)){throw "The game has no $need"}}
$walk="$root/out/Walk/Walk.exe"
Wait-Runs @(foreach($api in $apis){foreach($frame in 30,45){Start-Game "game-$api-$frame" $walk -Frame $frame -Api $api}})
foreach($api in $apis){
    $moved=[Picture]::Changed("$root/game-$api-30/picture.tga","$root/game-$api-45/picture.tga",200,1080,60,660)
    "$api game changed pixels: $moved"
    if($moved -lt 2000){throw "The character does not move in the exported game on $api"}
}
# Photo mode: the menu, the button, up and to the side, and a picture without the words. The game stands still.
$photos=foreach($api in $apis){Start-Game "photo-$api" $walk '--press "Esc|0.5,0.55|Up|Up|Enter"' -Frame 170 -Api $api}
Wait-Runs $photos
foreach($r in $photos){
    $made=@(Get-ChildItem "$($r.cwd)/Photos" -File -ErrorAction SilentlyContinue)
    if($made.Count -ne 1 -or $made[0].Extension -ne '.png' -or $made[0].Length -lt 10000){throw "$($r.name): $($made.Name)"}
}
# The picture all around: twice as wide as high, and its left edge goes on at its right one.
Add-Type -AssemblyName System.Drawing
$photos=foreach($api in $apis){Start-Game "around-$api" $walk '--press "Esc|0.5,0.55|Up|Up|E"' -Frame 190 -Api $api}
Wait-Runs $photos
foreach($r in $photos){
    $made=@(Get-ChildItem "$($r.cwd)/Photos" -File -ErrorAction SilentlyContinue)
    if($made.Count -ne 1 -or $made[0].Extension -ne '.png'){throw "$($r.name): $($made.Name)"}
    $picture=[Drawing.Bitmap]::new($made[0].FullName)
    $step=0;foreach($y in 0..($picture.Height-1)){$a=$picture.GetPixel(0,$y);$b=$picture.GetPixel($picture.Width-1,$y);$step+=[Math]::Abs($a.R-$b.R)+[Math]::Abs($a.G-$b.G)+[Math]::Abs($a.B-$b.B)}
    $step/=$picture.Height*3
    "$($r.name): $($picture.Width) x $($picture.Height), its ends differ by $($step.ToString('0.00')) of 255"
    if($picture.Width -ne 2*$picture.Height -or $step -gt 3){throw "$($r.name) is not whole"}
    if(!(Select-String -Path $made[0].FullName -Pattern "GPano:FullPanoWidthPixels=`"$($picture.Width)`"" -SimpleMatch -Quiet)){throw "$($r.name) does not say that it shows all directions"}
    $picture.Dispose()
}
'An imported character, its clips in play, a blend on the cutscene timeline and an exported game passed on Direct3D 11, Vulkan and OpenGL'
