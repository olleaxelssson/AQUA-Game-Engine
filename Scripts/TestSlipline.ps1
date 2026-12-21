# Checks the racer: simulation and tracks, then a finished run, its saved record and all three graphics APIs.
$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot
$bin="$engine/build/cmake/bgfx"
$out="$engine/build/slipline-test-$PID"
New-Item -ItemType Directory $out | Out-Null
$runs=@(
    @{name='finish';  frame=1300; args="--d3d11 --demo 1 --records `"$out/records`""},
    @{name='vulkan';  frame=480;  args='--vk --demo 5'},
    @{name='opengl';  frame=420;  args='--gl --demo 3'}
)
$checks=Start-Process "$bin/SliplineChecks.exe" "`"$engine/Slipline/Tracks`"" -PassThru -NoNewWindow
$null=$checks.Handle
foreach($r in $runs){
    $r.image="$bin/slipline-$($r.name)-$PID.tga"
    $r.process=Start-Process "$bin/Slipline.exe" "$($r.args) --screenshot slipline-$($r.name)-$PID --screenshot-frame $($r.frame)" -WorkingDirectory $bin -PassThru
    $null=$r.process.Handle # Keeps the exit code readable.
}
foreach($r in $runs){
    if(!$r.process.WaitForExit(60000)){$r.process.Kill();throw "$($r.name) did not finish"}
    if($r.process.ExitCode){throw "$($r.name) failed: $($r.process.ExitCode)"}
    if(!(Test-Path $r.image)){throw "$($r.name) made no picture"}
    $colors=[IO.File]::ReadAllBytes($r.image) | Select-Object -Skip 2000 -First 400000 | Group-Object -NoElement
    if($colors.Count -lt 60){throw "$($r.name) picture is blank"}
    Move-Item $r.image "$out/$($r.name).tga"
}
if(!$checks.WaitForExit(60000)){$checks.Kill();throw 'Checks did not finish'}
if($checks.ExitCode){throw 'Checks failed'}
$record=Get-Content "$out/records/1-breakwater.run" -TotalCount 1
if($record -notmatch '^SLIPLINE2 \d+ \d+$'){throw 'The finished run was not saved'}
"Slipline passed. Pictures: $out"
