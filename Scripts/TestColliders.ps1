# Add a capsule and a pass-through volume through the AQUA Inspector. Reopen the result.
$ErrorActionPreference = 'Stop'
$engine = Split-Path $PSScriptRoot -Parent
$root = Join-Path $engine ('build/studio-checks/' + [guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Runtime","$root/GameScripts" -ItemType Directory -Force | Out-Null
Copy-Item "$engine/Runtime/shaders","$engine/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
function Invoke-ColliderCheck($name, $flags) {
    $p = Start-Process "$engine/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --screenshot $name --screenshot-frame 105 $flags"
    if (!$p.WaitForExit(60000) -or $p.ExitCode -ne 0) { throw "AQUA failed during $name" }
    if ((Get-Item "$root/$name.tga").Length -lt 1000000) { throw "Incomplete capture during $name" }
}
Invoke-ColliderCheck edit '--ui-test --collider-check'
function Test-SavedShapes {
    $scene = Get-Content "$root/Studio.level" -Raw
    if ($scene -notmatch '(?m)^SHAPES 2\s+1 [01] 3 0 [^\r\n]+\s+1 0 2 1 ') { throw 'Expected a solid capsule and an independent sphere trigger' }
}
Test-SavedShapes
Set-Content "$root/check.txt" @('colliders 1','save') -Encoding ascii
Invoke-ColliderCheck reopen '--open Studio.level --run check.txt'
Test-SavedShapes
Write-Output 'AQUA collider Inspector and scene round trip passed'
