# Autosaves are offered and kept when a level opens as a project, by name or in a tab. A sound that is renamed stays in
# every open tab. A scene that physics cannot run stops play, and AQUA stays open.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime","$root/Game/Assets" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
Write-Output $root
function Invoke-Studio($name,$frame,$flags){
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --screenshot $name --screenshot-frame $frame $flags"
    $null=$p.Handle # Keeps the exit code readable.
    if(!$p.WaitForExit(40000)){$p.Kill();throw "Studio did not finish: $name"}
    if($p.ExitCode){throw "Studio failed: $name. $(Get-Content "$root/Studio.log" -Tail 3)"}
}
function Expect($text){ if(!(Select-String -Quiet -SimpleMatch $text "$root/Studio.log")){throw "The log has no: $text"} }
# The saved level and its newer autosave, which has one more object.
"select plinth`nsound Runtime/assets/hum.wav`nsave" | Set-Content "$root/make.txt" -Encoding ascii
Invoke-Studio make 40 '--run make.txt'
Copy-Item "$root/Studio.level" "$root/saved.level"
"spawn box`nsave" | Set-Content "$root/more.txt" -Encoding ascii
Invoke-Studio more 40 '--run more.txt'
$saved=[IO.File]::ReadAllText("$root/saved.level").Replace('"Runtime/assets/','"../Runtime/assets/').Replace('../Runtime/assets/hum.wav','Assets/hum.wav')
$newer=[IO.File]::ReadAllText("$root/Studio.level").Replace('"Runtime/assets/','"../Runtime/assets/').Replace('../Runtime/assets/hum.wav','Assets/hum.wav')
if($newer -notmatch '"Box'){throw 'No box to recover'}
Copy-Item "$root/Runtime/assets/hum.wav" "$root/Game/Assets"
foreach($at in 'a','b','Assets/c'){
    $fix={param($t) if($at -eq 'Assets/c'){$t.Replace('"../Runtime','"../../Runtime').Replace('"Assets/hum.wav','"hum.wav')}else{$t}}
    [IO.File]::WriteAllText("$root/Game/$at.level",(& $fix $saved))
    [IO.File]::WriteAllText("$root/Game/$at.level.autosave",(& $fix $newer))
    (Get-Item "$root/Game/$at.level").LastWriteTime=(Get-Date).AddMinutes(-5)
}
"PROJECT1`n`"Game`"`n`"a.level`"" | Set-Content "$root/Game/Game.aqua-proj" -Encoding ascii
# Nobody answers: the autosaves stay.
Invoke-Studio wait 30 "--ui-test --autosave-check --stop-recover --project Game --open `"$root/Game/b.level`""
foreach($at in 'a','b'){
    Expect "Found unsaved changes in $at.level.autosave"
    if(!(Test-Path "$root/Game/$at.level.autosave")){throw "Opening $at deleted its autosave"}
}
Invoke-Studio recover 150 '--ui-test --autosave-check --project Game'
foreach($at in 'a','Assets/c'){
    if(!(Select-String -Quiet '^"Box' "$root/Game/$at.level")){throw "$at was not recovered"}
    if(Test-Path "$root/Game/$at.level.autosave"){throw "Saving $at left its autosave"}
}
if(!(Test-Path "$root/Game/Assets/wind.wav") -or (Test-Path "$root/Game/Assets/hum.wav")){throw 'The sound was not renamed'}
if(!(Select-String -Quiet -SimpleMatch '"Assets/wind.wav"' "$root/Game/a.level")){throw 'The other tab still has the old sound'}
# A scene that never had a name has only its autosave.
New-Item "$root/Lost" -ItemType Directory | Out-Null
[IO.File]::WriteAllText("$root/Lost/a.level",$saved.Replace('"Assets/hum.wav','"../Runtime/assets/hum.wav'))
[IO.File]::WriteAllText("$root/Lost/Untitled 1.level.autosave",$newer.Replace('"Assets/hum.wav','"../Runtime/assets/hum.wav'))
"PROJECT1`n`"Lost`"`n`"a.level`"" | Set-Content "$root/Lost/Lost.aqua-proj" -Encoding ascii
Invoke-Studio lost 90 '--ui-test --project Lost --clicks "Recover|Save"'
Expect 'Recovered Untitled 1.level.autosave'
if(!(Select-String -Quiet '^"Box' "$root/Lost/Untitled 1.level")){throw 'The scene without a name was not recovered'}
if(Test-Path "$root/Lost/Untitled 1.level.autosave"){throw 'The autosave of the scene without a name stayed'}
# 900 balls in one place are too many contacts.
"select copper`nrepeat 900 0 0 0`nplay" | Set-Content "$root/crowd.txt" -Encoding ascii
Invoke-Studio crowd 40 '--run crowd.txt'
Expect 'Play stopped: Physics capacity exceeded'
# A fault leaves a report for a person and one for Visual Studio. No window waits for an answer here.
"crash" | Set-Content "$root/crash.txt" -Encoding ascii
$p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList '--d3d11 --screenshot crash --screenshot-frame 60 --run crash.txt'
$null=$p.Handle
if(!$p.WaitForExit(40000)){$p.Kill();throw 'AQUA did not end after a fault'}
if(!$p.ExitCode){throw 'AQUA had no fault'}
$report=@(Get-Item "$root/Crashes/crash-*.txt")
if($report.Count -ne 1 -or (Get-Content $report[0] -TotalCount 1) -notmatch '^AQUA stopped by the fault c0000005 in aqua.exe at [0-9a-f]+$'){throw 'No crash report'}
if(!(Select-String -Quiet 'Starting on' $report[0])){throw 'The report has no log'}
if([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($report[0].FullName.Replace('.txt','.dmp')),0,4) -ne 'MDMP'){throw 'No dump for Visual Studio'}
Expect 'stopped by the fault'
'Autosave recovery at every way to open and of a scene without a name, renamed sound in another tab, a failed simulation and a crash report passed'
