$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot -Parent
$root=Join-Path $engine ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime" -ItemType Directory -Force | Out-Null
Copy-Item "$engine/Runtime/shaders","$engine/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
Write-Output $root
$p=Start-Process "$engine/build/cmake/bgfx/Studio.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList '--d3d11 --ui-test --hub --fps-check --screenshot editor --screenshot-frame 290'
if(!$p.WaitForExit(60000) -or $p.ExitCode -ne 0){throw 'Shooter playtest failed'}
$run=Get-Content "$root/fps.log"
foreach($state in '^saved$','^upload$','^elimination$','^sidearm$','^timeout$','^defeat$','^110 0 24 -14 ','^130 1 22 -14 ','^160 1 22 -11','^170 .* 1$','^190 .* 0$','^270 1 24 -11','^exit 0$'){
    if(!($run -match $state)){throw "Missing shooter state $state"}
}
if((($run -match '^170 ')[0].Substring(4)) -ne (($run -match '^180 ')[0].Substring(4))){throw 'Pause did not freeze the match'}
'Breakwater creation, save, deploy, movement, shooting, reload, pause, clean exit and round simulation checks passed'
