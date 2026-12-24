# Drag the capsule and trigger handles in AQUA. Reopen the result.
$ErrorActionPreference = 'Stop'
$engine = Split-Path $PSScriptRoot -Parent
$root = Join-Path $engine ('build/studio-checks/' + [guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/Runtime","$root/GameScripts" -ItemType Directory -Force | Out-Null
Copy-Item "$engine/Runtime/shaders","$engine/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
function Invoke-ColliderCheck($name, $flags) {
    $p = Start-Process "$engine/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --screenshot $name --screenshot-frame 285 $flags"
    if (!$p.WaitForExit(60000) -or $p.ExitCode -ne 0) { throw "AQUA failed during $name" }
    if ((Get-Item "$root/$name.tga").Length -lt 1000000) { throw "Incomplete capture during $name" }
}
Invoke-ColliderCheck edit '--ui-test --collider-check'
function Test-SavedShapes {
    $scene = Get-Content "$root/Studio.level" -Raw
    if ($scene -notmatch '(?m)^SHAPES 3\s+1 1 1 0 [^\r\n]+\s+1 0 3 0 [^\r\n]+\s+1 0 2 1 ') { throw 'Expected a primary box, a solid capsule and an independent sphere trigger' }
    $rows = ($scene -split '(?m)^SHAPES 3\r?\n')[1] -split '\r?\n'
    $box = [double[]]($rows[0].Trim() -split '\s+')
    $capsule = [double[]]($rows[1].Trim() -split '\s+')
    $trigger = [double[]]($rows[2].Trim() -split '\s+')
    if ([Math]::Abs($box[4]) -lt .1 -or [Math]::Abs($box[9]) -lt 1 -or $box[10] -lt 3) { throw 'The primary box handles did not change all three properties' }
    if ([Math]::Abs($capsule[4]) -lt .1 -or [Math]::Abs($trigger[4]) -lt .1) { throw 'Move did not change both centers' }
    if ([Math]::Abs($capsule[9] - 90) -lt 1 -and [Math]::Abs($capsule[8]) -lt 1) { throw 'Rotate did not turn the capsule' }
    if ($capsule[10] -lt 1.4 -or $capsule[11] -lt 2.8 -or $trigger[10] -lt 1.4) { throw 'Scale did not resize both shapes' }
    $model = (($scene -split '\r?\n' | Where-Object { $_ -like '"Plinth"*' }) -split ' ')
    $expected = 0,.38,0,0,0,0,2.5,.76,2.5
    for ($i = 0; $i -lt 9; $i++) {
        if ([Math]::Abs([double]$model[3 + $i] - $expected[$i]) -gt .001) { throw 'The model moved with the collider' }
    }
}
Test-SavedShapes
Set-Content "$root/check.txt" @('colliders 1','save') -Encoding ascii
Invoke-ColliderCheck reopen '--open Studio.level --run check.txt'
Test-SavedShapes
# The overlay stays quick with many different shapes, and a missing model of a solid plant does not end AQUA.
$copy = Join-Path $root 'Runtime/assets'
$rows = 0..299 | ForEach-Object { $s = (0.3 + $_ * .001).ToString([Globalization.CultureInfo]::InvariantCulture); "`"Rock $_`" `"stone.glb#mesh0.0`" `"`" $(($_ % 20) - 10) 0 $([Math]::Floor($_ / 20)) 0 0 0 $s $s $s 1 1 1 0 1 1 1 0.6 0.2 1 1 -1 `"`" `"`" `"`" `"`" 0 0 0 1 1 `"`" `"`" 0 65535 0" }
$forest = [IO.File]::ReadAllText("$copy/Forest.level")
$head = ($forest -split '\r?\n')[0] -replace '^(\S+) \d+', '$1 300'
[IO.File]::WriteAllText("$copy/Rocks.level", "$head`n$($rows -join "`n")`nASSETS 0`nCOLLIDERS 300 $((0..299 | ForEach-Object { "$_ 4" }) -join ' ')`n")
$solid = [regex]::Replace($forest, '(?m)^("Trees" "@terrain" "" 0 0 0 0 0 0 1 1 1 1 1 1 0 1) 0 ', '$1 1 ')
if ($solid -eq $forest) { throw 'The ground of Forest.level has another form' }
[IO.File]::WriteAllText("$copy/Forest.level", $solid.TrimEnd() + "`nTRUNKS 1`n0 0 0.2`n")
Set-Content "$root/on.txt" 'colliders 1' -Encoding ascii
$clock = [Diagnostics.Stopwatch]::StartNew()
Invoke-ColliderCheck rocks '--open Runtime/assets/Rocks.level --then 10 on.txt'
if ((Get-Content "$root/Studio.log" -Raw) -notmatch 'Opened Runtime/assets/Rocks.level') { throw 'The rocks did not open' }
if ($clock.Elapsed.TotalSeconds -gt 15) { throw "285 frames of 300 shapes took $($clock.Elapsed.TotalSeconds) s" }
Remove-Item "$copy/tree.glb"
Invoke-ColliderCheck trunks '--open Runtime/assets/Forest.level --then 10 on.txt'
if ((Get-Content "$root/Studio.log" -Raw) -notmatch '> colliders 1') { throw 'The overlay did not show' }
Write-Output "300 shapes: $([int]$clock.Elapsed.TotalSeconds) s with the start of AQUA"
Write-Output 'AQUA collider viewport move, rotate, scale and scene round trip passed'
