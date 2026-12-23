# An exported game that begins with a cutscene and is then played from behind a character, and the evening of Day in AQUA while nothing plays.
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
[IO.File]::WriteAllText("$root/scene.level",@"
LEVEL9 5 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 ""
"Floor" "@box" "" 0 -0.5 0 0 0 0 40 1 40 0.5 0.5 0.5 0 0.9 1 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
"Player start" "" "" 0 0.1 0 0 0 0 1 1 1 1 1 1 0 0.5 0 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
"Post" "@box" "" 2 1 6 0 0 0 1 2 1 0.8 0.2 0.1 0 0.9 1 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
"Film" "" "" 0 0 0 0 0 0 1 1 1 1 1 1 0 0.5 0 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
"Sky" "" "" 0 0 0 0 0 0 1 1 1 1 1 1 0 0.5 0 1 0.5 0.2 1 1 -1 "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0
ASSETS 0
"@)
# The game opens on a close view of the walker, who comes from the side. Its event turns on a channel.
Set-Content "$root/opening.sequence" "length 2`nshot 0 eye 3 1.3 3 look 0 0.9 3 fov 40`nmark 0 walker at 0 0 1.5 face 0 play walk`nmark 2 walker at 0 0 4 face 0 play walk`nsay 0 2 Tove Here we go.`nevent 1 9" -Encoding ascii
function Start-Studio($run,$commands,$frame=60){
    New-Item "$root/$run" -ItemType Directory | Out-Null
    Set-Content "$root/$run.txt" $commands -Encoding ascii
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --open scene.level --screenshot $run/picture --screenshot-frame $frame --run $run.txt"
    $null=$p.Handle
    @{name=$run;process=$p}
}
function Wait-All($runs){
    foreach($r in $runs){
        if(!$r.process.WaitForExit(40000)){$r.process.Kill();throw "$($r.name) did not finish"}
        if($r.process.ExitCode){throw "$($r.name) failed: $($r.process.ExitCode) $(Get-Content "$root/$($r.name)/player-error.txt" -ErrorAction SilentlyContinue)"}
    }
}
function Read-Picture($name){,[IO.File]::ReadAllBytes("$root/$name/picture.tga")}
Wait-All @(Start-Studio 'prepare' "spawn Runtime/assets/walker.glb`nselect walker`nuncomponent Animate`ncomponent Avatar distance 3`ncomponent Walk pace 1`nselect Film`ncomponent Cutscene sequence opening.sequence`nselect Sky`ncomponent Day hour 21 minutes 0`nsave")
$saved=[IO.File]::ReadAllText("$root/scene.level")
if(!$saved.Contains('opening.sequence')){throw "No cutscene in the level: $(Get-Content "$root/Studio.log" -Tail 5)"}
$saved=$saved -replace '("walker" "" "" 0) 1 0','$1 0 0'
[IO.File]::WriteAllText("$root/scene.level",$saved)
# The evening shows while nothing plays, and a save keeps the sun of the scene.
Wait-All @((Start-Studio 'evening' "air 1`nselect Floor`nsave"),(Start-Studio 'day' "select Floor"),(Start-Studio 'film' "select Floor`nplay"),(Start-Studio 'export' "export out/Film Film"))
$evening=[Pictures]::Difference((Read-Picture 'evening'),(Read-Picture 'day'),300,860,130,420)
if($evening -lt 100000){throw "Day does not show in the editor: $evening pixels"}
if([IO.File]::ReadAllLines("$root/scene.level")[0] -ne ($saved -split "`r?`n")[0]){throw 'The hour of Day went into the saved scene'}
& "$PSScriptRoot/Unpack.ps1" "$root/out/Film/data.pack" "$root/unpacked"
if(!(Get-ChildItem "$root/unpacked" -Recurse -Filter opening.sequence)){throw "The game has no cutscene: $(Get-Content "$root/Studio.log" -Tail 5)"}
$games=foreach($api in 'd3d11','vk','gl'){foreach($part in @('film',20),@('behind',330)){
    $cwd=New-Item "$root/$api-$($part[0])" -ItemType Directory
    $p=Start-Process "$root/out/Film/Film.exe" "--$api --screenshot picture --screenshot-frame $($part[1])" -WorkingDirectory $cwd -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name="$api-$($part[0])";process=$p}
}}
Wait-All $games
foreach($api in 'd3d11','vk','gl'){
    $cut=[Pictures]::Difference((Read-Picture "$api-film"),(Read-Picture "$api-behind"),100,1180,60,660)
    "$api changed pixels from the cutscene to the view from behind: $cut"
    if($cut -lt 40000){throw "The cutscene does not give the view back on $api"}
}
"AQUA changed pixels from day to evening: $evening"
'A cutscene, a player seen from behind and the evening of Day in AQUA passed; the exported game passed on Direct3D 11, Vulkan and OpenGL'
