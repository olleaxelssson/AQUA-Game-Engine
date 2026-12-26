# Drag the capsule and trigger handles in AQUA. Reopen the result.
. "$PSScriptRoot/Testing.ps1"
New-Home $root
$scene="$root/Studio.level"
function Test-SavedShapes{
    Assert-File $scene '^SHAPES 3\s+1 1 1 0 .+\s+1 0 3 0 .+\s+1 0 2 1 ' # A primary box, a solid capsule and an independent sphere trigger.
    $rows=((Read-Text $scene) -split '(?m)^SHAPES 3\n')[1] -split '\n'
    $box,$capsule,$trigger=foreach($row in $rows[0..2]){,[double[]]($row.Trim() -split '\s+')}
    if((Test-Near $box[4] 0 .1) -or (Test-Near $box[9] 0 1) -or $box[10] -lt 3){throw 'The primary box handles did not change all three properties'}
    if((Test-Near $capsule[4] 0 .1) -or (Test-Near $trigger[4] 0 .1)){throw 'Move did not change both centers'}
    if((Test-Near $capsule[9] 90 1) -and (Test-Near $capsule[8] 0 1)){throw 'Rotate did not turn the capsule'}
    if($capsule[10] -lt 1.4 -or $capsule[11] -lt 2.8 -or $trigger[10] -lt 1.4){throw 'Scale did not resize both shapes'}
    $model=(Select-String '^"Plinth"' $scene).Line -split ' '
    $expected=0,.38,0,0,0,0,2.5,.76,2.5
    for($i=0;$i -lt 9;$i++){if(!(Test-Near $model[3+$i] $expected[$i] .001)){throw 'The model moved with the collider'}}
}
Invoke-Aqua edit '--ui-test --collider-check' -Frame 285
Test-SavedShapes
Invoke-Aqua reopen '--open Studio.level' -Frame 285 -Commands 'colliders 1','save'
Test-SavedShapes
# The overlay stays quick with many different shapes, and a missing model of a solid plant does not end AQUA.
$copy="$root/Runtime/assets"
$rows=foreach($i in 0..299){$size=0.3+$i*.001;Format-Object "Rock $i" "$(($i%20)-10) 0 $([Math]::Floor($i/20))" "$size $size $size" -Model 'stone.glb#mesh0.0'}
Write-Level "$copy/Rocks.level" $rows "COLLIDERS 300 $((0..299 | ForEach-Object {"$_ 4"}) -join ' ')"
$forest=Read-Text "$copy/Forest.level"
$solid=[regex]::Replace($forest,'(?m)^("Trees" "@terrain" "" 0 0 0 0 0 0 1 1 1 1 1 1 0 1) 0 ','$1 1 ')
if($solid -eq $forest){throw 'The ground of Forest.level has another form'}
[IO.File]::WriteAllText("$copy/Forest.level",$solid.Replace("`nFILES ","`nTRUNKS 1`n0 0 0.2`nFILES "))
$clock=[Diagnostics.Stopwatch]::StartNew()
Invoke-Aqua rocks '--open Runtime/assets/Rocks.level' -Frame 285 -Then 10,'colliders 1'
Assert-File "$root/Studio.log" 'Opened Runtime/assets/Rocks\.level'
if($clock.Elapsed.TotalSeconds -gt 15){throw "285 frames of 300 shapes took $($clock.Elapsed.TotalSeconds) s"}
"300 shapes: $([int]$clock.Elapsed.TotalSeconds) s with the start of AQUA"
Remove-Item "$copy/tree.glb"
Invoke-Aqua trunks '--open Runtime/assets/Forest.level' -Frame 285 -Then 10,'colliders 1'
Assert-File "$root/Studio.log" 'Opened Runtime/assets/Forest\.level(.*\n)*.*> colliders 1' # The overlay showed there.
'AQUA collider viewport move, rotate, scale and scene round trip passed'
