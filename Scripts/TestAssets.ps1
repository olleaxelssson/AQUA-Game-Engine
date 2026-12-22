# Pictures in Content and the open scene follow a texture that changes, disappears and comes back while AQUA runs. Files
# that do not use it are not loaded again. Assets dragged from Content land in the scene, and a restart shows the same.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$base=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $base
function Write-Picture($path,$color){"P3`n8 8`n255`n"+("$color`n"*64) | Set-Content $path -Encoding ascii}
function Write-Level($path,$name,$texture,$material,$x){
    "LEVEL9 1 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 `"`"`n"+
        "`"$name`" `"@box`" `"$texture`" $x 1 0 0 0 0 2 2 2 1 1 1 0.1 0.45 1 1 0.5 0.2 1 1 -1 "+
        "`"`" `"`" `"`" `"`" 0 0 0 1 1 `"$material`" `"`" 0 65535 0`nASSETS 0" | Set-Content $path -Encoding ascii
}
function Start-Studio($root,$api,$name,$frame,$flags){
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--$api --screenshot $name --screenshot-frame $frame --project Game $flags"
    $null=$p.Handle # Keeps the exit code readable.
    $p
}
function Wait-Studio($runs){
    foreach($p in $runs){
        if(!$p.WaitForExit(60000)){$runs | Where-Object {!$_.HasExited} | ForEach-Object {$_.Kill()};throw 'Studio did not finish'}
        if($p.ExitCode){throw "Studio failed: $($p.ExitCode)"}
    }
}
# Pixels that are mostly red, green or blue.
function Measure-Colors($file){
    $b=[IO.File]::ReadAllBytes($file);$n=@{red=0;blue=0}
    for($i=18;$i+3 -lt $b.Length;$i+=$b[16]/8){
        if($b[$i+2] -gt 110 -and $b[$i+2] -gt 2.5*$b[$i] -and $b[$i+2] -gt 2.5*$b[$i+1]){$n.red++}
        elseif($b[$i] -gt 110 -and $b[$i] -gt 2.5*$b[$i+2] -and $b[$i] -gt 2.5*$b[$i+1]){$n.blue++}
    }
    $n
}
$apis='d3d11','vk','gl'
$first=foreach($api in $apis){
    $root="$base/$api";$game="$root/Game"
    New-Item "$root/Runtime","$game/Assets" -ItemType Directory -Force | Out-Null
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
    New-Item "$root/.studio-test" -ItemType File | Out-Null
    Write-Picture "$game/Assets/T.ppm" '255 0 0'
    Write-Picture "$game/Assets/U.ppm" '0 160 0'
    Write-Picture "$game/next.ppm" '0 0 255'
    (Get-Item "$game/next.ppm").LastWriteTime=(Get-Date).AddMinutes(1) # AQUA finds a change by the time of the file.
    foreach($m in @('A','T'),@('C','U')){"MATERIAL1`n`"$($m[1]).ppm`" 1 1 1 0.1 0.45 `"`" `"`" `"`" `"`" 0 0 0 1 1" | Set-Content "$game/Assets/$($m[0]).material" -Encoding ascii}
    Write-Level "$game/Assets/B.prefab" Crate T.ppm '' 0
    Write-Level "$game/Main.level" Wall '' Assets/A.material 0
    "PROJECT1`n`"Game`"`n`"Main.level`"" | Set-Content "$game/Game.aqua-proj" -Encoding ascii
    Start-Studio $root $api before 290 '--ui-test --assets-check'
}
Wait-Studio $first
Wait-Studio @(foreach($api in $apis){Start-Studio "$base/$api" $api after 1190 '--ui-test --assets-check'})
foreach($api in $apis){ # The log has both runs: one picture in the first, and four in the second for a file that uses T.ppm.
    $before=Measure-Colors "$base/$api/Game/before.tga";$after=Measure-Colors "$base/$api/Game/after.tga"
    if($before.red -lt 2000 -or $after.blue -lt 2000 -or $after.red -gt $before.red/20){throw "$api shows the old picture: red $($before.red) to $($after.red), blue $($before.blue) to $($after.blue)"}
    $log=Get-Content "$base/$api/Studio.log"
    foreach($want in @('A.material',5),@('B.prefab',5),@('C.material',2)){
        $made=@($log -match "Rendered preview $([regex]::Escape($want[0]))").Count
        if($made -ne $want[1]){throw "$api made the preview of $($want[0]) $made times, not $($want[1])"}
    }
    if($log -match 'Reloading .*U\.ppm'){throw "$api loaded an unchanged picture again"}
    if(!($log -match 'No thumbnail|failed|Cannot')){throw "$api does not report the missing picture"}
}
Move-Item "$base/d3d11/Game/Assets/T.ppm" "$base/d3d11/Game/next.ppm"
Write-Picture "$base/d3d11/Game/Assets/T.ppm" '255 0 0'
Wait-Studio @(Start-Studio "$base/d3d11" d3d11 dropped 1330 '--ui-test --assets-check')
$saved=Get-Content "$base/d3d11/Game/Main.level" -Raw
if($saved -notmatch '"Assets/B\.prefab"'){throw 'The dragged prefab is not in the scene'}
if($saved -notmatch '"Box" "@box" "Assets/U\.ppm"'){throw 'The dragged picture is not on the box'}
Wait-Studio @(Start-Studio "$base/d3d11" d3d11 again 60 '')
$again=Measure-Colors "$base/d3d11/Game/again.tga"
if($again.blue -lt 2000 -or $again.red -gt 500){throw "A restart shows the old picture: red $($again.red), blue $($again.blue)"}
'Changed, missing and returned textures in Content and the scene, dragged assets and restart passed on Direct3D 11, Vulkan and OpenGL'
