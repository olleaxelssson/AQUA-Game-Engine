# Imports a character with bones, plays its clips in AQUA and on the cutscene timeline, and exports it as a game.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
public static class Pictures {
    // Pixels that differ clearly between two TGA pictures of the same size, in the part without panels.
    public static int Difference(byte[] a, byte[] b, int left, int right, int top, int bottom) {
        int width = a[12] + a[13] * 256, height = a[14] + a[15] * 256, size = a[16] / 8, count = 0;
        bool down = (a[17] & 32) != 0;
        for (int y = top; y < bottom; y++)
            for (int x = left; x < right; x++) {
                int i = 18 + a[0] + ((down ? y : height - 1 - y) * width + x) * size, d = 0;
                for (int c = 0; c < 3; c++) d += System.Math.Abs(a[i + c] - b[i + c]);
                if (d > 40) count++;
            }
        return count;
    }
}
'@
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/build/cmake/bgfx" -ItemType Directory -Force | Out-Null
New-Item "$root/Runtime" -ItemType Directory | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
Copy-Item "$EngineRoot/build/cmake/bgfx/Player.exe","$EngineRoot/build/cmake/bgfx/redist" "$root/build/cmake/bgfx" -Recurse
foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
    $to=$root+$license.FullName.Substring($EngineRoot.Length)
    New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
    Copy-Item $license.FullName $to
}
# A floor, a camera that looks at the origin, the character, and a mark where the exported game starts.
[IO.File]::WriteAllText("$root/scene.level",@'
LEVEL9 2 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 ""
"Floor" "@box" "" 0 -0.5 0 0 0 0 20 1 20 0.5 0.5 0.5 0 0.9 1 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
"Player start" "" "" 0 0.1 3 0 3.14159 0 1 1 1 1 1 1 0 0.5 0 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
ASSETS 0
'@)
Set-Content "$root/act.sequence" "length 4`nshot 0 eye 3 1.2 0 look 0 1 0 fov 40`nmark 0 walker at 0 0 0 face 0 play idle`nmark 1 walker at 0 0 0 face 0 play idle`nmark 4 walker at 0 0 0 face 0 play walk" -Encoding ascii
function Start-Studio($api,$run,$level,$commands,$frame=60){
    $home0="$root/$api-$run"
    New-Item $home0 -ItemType Directory | Out-Null
    Set-Content "$root/$api-$run.txt" $commands -Encoding ascii
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--$api --open $level --screenshot $api-$run/picture --screenshot-frame $frame --run $api-$run.txt"
    $null=$p.Handle
    @{name="$api-$run";process=$p}
}
function Wait-Studio($runs){
    foreach($r in $runs){
        if(!$r.process.WaitForExit(40000)){$r.process.Kill();throw "$($r.name) did not finish"}
        if($r.process.ExitCode){throw "$($r.name) failed: $($r.process.ExitCode)"}
    }
}
function Read-Picture($name){,[IO.File]::ReadAllBytes("$root/$name/picture.tga")}
Wait-Studio @(Start-Studio 'd3d11' 'prepare' 'scene.level' "spawn Runtime/assets/walker.glb`nselect walker`nsave")
$saved=[IO.File]::ReadAllText("$root/scene.level") -replace '("walker" "" "" 0) 1 0','$1 0 0'
[IO.File]::WriteAllText("$root/scene.level",$saved)
foreach($need in 'walker.glb#pose1.0','walker.glb#pose1.1',' Animate'){if(!$saved.Contains($need)){throw "The saved scene has no $need"}}
$walks="select walker`ncomponent Animate clip 1`n"
$look="cutscene act.sequence`ncut_preview 1`ncut_time"
foreach($api in 'd3d11','vk','gl'){
    Wait-Studio @((Start-Studio $api 'rest' 'scene.level' 'select Floor'),(Start-Studio $api 'idle' 'scene.level' "select Floor`nplay"),
                  (Start-Studio $api 'walk' 'scene.level' "${walks}select Floor`nplay" 75),(Start-Studio $api 'cutidle' 'scene.level' "$look 0.5"),
                  (Start-Studio $api 'cutblend' 'scene.level' "$look 1.08"),(Start-Studio $api 'cutwalk' 'scene.level' "$look 1.25"))
    $rest=Read-Picture "$api-rest"; $cut=Read-Picture "$api-cutidle"
    $idle=[Pictures]::Difference($rest,(Read-Picture "$api-idle"),300,860,130,420)
    $walk=[Pictures]::Difference($rest,(Read-Picture "$api-walk"),300,860,130,420)
    $blend=[Pictures]::Difference($cut,(Read-Picture "$api-cutblend"),300,860,130,420)
    $step=[Pictures]::Difference($cut,(Read-Picture "$api-cutwalk"),300,860,130,420)
    "$api changed pixels: idle $idle, walk $walk, timeline blend $blend, timeline walk $step"
    if($walk -lt 150 -or $walk -lt $idle*2){throw "$api does not play the walk"}
    if($blend -lt 300 -or $step -lt $blend*1.5){throw "$api does not blend from idle to walk on the timeline"}
}
# The exported game finds the character, and its clip follows its movement.
Wait-Studio @(Start-Studio 'd3d11' 'export' 'scene.level' "select walker`nuncomponent Animate`ncomponent Move x 2 y 0 seconds 2`ncomponent Walk pace 1`nborrow Runtime/assets/walker.glb`nselect Floor`ncomponent PhotoMode`nsave`nexport out/Walk Walk")
if(!(Test-Path "$root/out/Walk/Walk.exe")){throw "Nothing exported: $(Get-Content "$root/Studio.log" -Tail 5)"}
& "$PSScriptRoot/Unpack.ps1" "$root/out/Walk/data.pack" "$root/unpacked"
if(!(Get-ChildItem "$root/unpacked" -Recurse -Filter walker.glb)){throw 'The game has no walker.glb'}
if(!(Get-ChildItem "$root/unpacked" -Recurse -Filter walker.glb.clips)){throw 'The game has no clips of the other character'}
$games=foreach($api in 'd3d11','vk','gl'){foreach($frame in 30,45){
    $cwd=New-Item "$root/game-$api-$frame" -ItemType Directory
    $p=Start-Process "$root/out/Walk/Walk.exe" "--$api --screenshot picture --screenshot-frame $frame" -WorkingDirectory $cwd -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name="game-$api-$frame";process=$p}
}}
Wait-Studio $games
foreach($api in 'd3d11','vk','gl'){
    $moved=[Pictures]::Difference((Read-Picture "game-$api-30"),(Read-Picture "game-$api-45"),200,1080,60,660)
    "$api game changed pixels: $moved"
    if($moved -lt 2000){throw "The character does not move in the exported game on $api"}
}
# Photo mode: the menu, the button, up and to the side, and a picture without the words. The game stands still.
$photos=foreach($api in 'd3d11','vk','gl'){
    $cwd=New-Item "$root/photo-$api" -ItemType Directory
    $p=Start-Process "$root/out/Walk/Walk.exe" "--$api --press `"Esc|0.5,0.55|Up|Up|Enter`" --screenshot picture --screenshot-frame 170" -WorkingDirectory $cwd -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name="photo-$api";process=$p}
}
Wait-Studio $photos
foreach($r in $photos){
    $made=@(Get-ChildItem "$root/$($r.name)/Photos" -File -ErrorAction SilentlyContinue)
    if($made.Count -ne 1 -or $made[0].Extension -ne '.png' -or $made[0].Length -lt 10000){throw "$($r.name): $($made.Name)"}
}
'An imported character, its clips in play, a blend on the cutscene timeline and an exported game passed on Direct3D 11, Vulkan and OpenGL'
