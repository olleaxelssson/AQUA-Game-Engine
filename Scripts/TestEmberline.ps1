# Checks the story game: a full automated playthrough, then pictures from four moments on the three graphics APIs. Silent.
$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot
$bin="$engine/build/cmake/bgfx"
$out="$engine/build/emberline-test-$PID"
New-Item -ItemType Directory $out | Out-Null
$runs=@(
    @{name='cutscene'; args='--d3d11 --bot 17'},
    @{name='climb';    args='--vk --bot 35.5'},
    @{name='puzzle';   args='--gl --bot 50'},
    @{name='stair';    args='--d3d11 --bot 100'}
)
$checks=Start-Process "$bin/EmberlineChecks.exe" "`"$engine/Emberline/Data`"" -PassThru -NoNewWindow
$null=$checks.Handle
foreach($r in $runs){
    $r.image="$bin/emberline-$($r.name)-$PID.tga"
    $r.process=Start-Process "$bin/Emberline.exe" "$($r.args) --screenshot emberline-$($r.name)-$PID --screenshot-frame 60" -WorkingDirectory $bin -PassThru
    $null=$r.process.Handle # Keeps the exit code readable.
}
foreach($r in $runs){
    if(!$r.process.WaitForExit(90000)){$r.process.Kill();throw "$($r.name) did not finish"}
    if($r.process.ExitCode){throw "$($r.name) failed: $($r.process.ExitCode)"}
    if(!(Test-Path $r.image)){throw "$($r.name) made no picture"}
    # The middle of the picture: cutscenes have black bars.
    $colors=[IO.File]::ReadAllBytes($r.image) | Select-Object -Skip 1500000 -First 300000 | Group-Object -NoElement
    if($colors.Count -lt 60){throw "$($r.name) picture is blank"}
    Move-Item $r.image "$out/$($r.name).tga"
}
if(!$checks.WaitForExit(60000)){$checks.Kill();throw 'Checks did not finish'}
if($checks.ExitCode){throw 'Checks failed'}
"Emberline passed. Pictures: $out"
