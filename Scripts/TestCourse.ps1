$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot -Parent
$root=Join-Path $engine ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime" -ItemType Directory -Force | Out-Null
Copy-Item "$engine/Runtime/shaders","$engine/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
Write-Output $root
$p=Start-Process "$engine/build/cmake/bgfx/Studio.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList '--d3d11 --ui-test --hub --course-check --screenshot editor --screenshot-frame 938'
if(!$p.WaitForExit(60000) -or $p.ExitCode -ne 0){throw 'Course playtest failed'}
$run=Get-Content "$root/course.log"
foreach($state in '^100 0 0 ','^270 2 1 ','^310 1 0 ','^900 3 6 '){
    if(!($run -match $state)){throw "Missing course state $state"}
}
if((($run -match '^330 ')[0].Substring(4)) -ne (($run -match '^340 ')[0].Substring(4))){throw 'Pause did not freeze the marble'}
if((Get-Content "$root/course-return.log") -ne '12 0 0'){throw 'Expected Arcade handling, initial position and a clean scene'}
'Course creation, handling, save, collision, retry, pause, six pickups, finish and exit passed'
