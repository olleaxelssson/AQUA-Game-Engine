# Checks the incremental game: its rules, a played minute with its saved game, and pictures on all three graphics APIs.
$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot
$bin="$engine/build/cmake/bgfx"
$out="$engine/build/firstlight-test-$PID"
New-Item -ItemType Directory $out | Out-Null
$runs=@(
    @{name='played'; frame=260; args="--d3d11 --ui-test --save `"$out/night.txt`""},
    @{name='dawn';   frame=440; args="--d3d11 --ui-test --play 33 --save `"$out/dawn.txt`""},
    @{name='vulkan'; frame=90;  args='--vk --play 9 --star'},
    @{name='opengl'; frame=90;  args='--gl --play 28'}
)
$checks=Start-Process "$bin/FirstlightChecks.exe" "`"$out`"" -PassThru -NoNewWindow
$null=$checks.Handle
foreach($r in $runs){
    $r.image="$bin/firstlight-$($r.name)-$PID.tga"
    $r.process=Start-Process "$bin/Firstlight.exe" "$($r.args) --screenshot firstlight-$($r.name)-$PID --screenshot-frame $($r.frame)" -WorkingDirectory $bin -PassThru
    $null=$r.process.Handle # Keeps the exit code readable.
}
foreach($r in $runs){
    if(!$r.process.WaitForExit(40000)){$r.process.Kill();throw "$($r.name) did not finish"}
    if($r.process.ExitCode){throw "$($r.name) failed: $($r.process.ExitCode)"}
    if(!(Test-Path $r.image)){throw "$($r.name) made no picture"}
    $colors=[IO.File]::ReadAllBytes($r.image) | Select-Object -Skip 2000 -First 400000 | Group-Object -NoElement
    if($colors.Count -lt 60){throw "$($r.name) picture is blank"}
    Move-Item $r.image "$out/$($r.name).tga"
}
if(!$checks.WaitForExit(40000)){$checks.Kill();throw 'Checks did not finish'}
if($checks.ExitCode){throw 'Checks failed'}
# 40 strikes, two fireflies (15 + 17.25), then the star: 40 light made by hand and a little from the fireflies.
$v=(Get-Content "$out/night.txt")[1] -split ' '
if([double]$v[1] -lt 40 -or [double]$v[1] -gt 43 -or $v[8] -ne '2'){throw "Unexpected saved game: $v"}
$v=(Get-Content "$out/dawn.txt")[1] -split ' '
if([double]$v[2] -lt 4 -or $v[4] -ne '1' -or [double]$v[1] -gt 5){throw "Dawn did not start a new night: $v"}
"Firstlight passed. Pictures: $out"
