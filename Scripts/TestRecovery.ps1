# Autosaves are offered and kept when a level opens as a project, by name or in a tab. A sound that is renamed stays in
# every open tab. A scene that physics cannot run stops play, and AQUA stays open.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root
$log="$root/Studio.log"
$game="$root/Game"
$lost="$root/Lost"
New-Item "$game/Assets",$lost -ItemType Directory | Out-Null
# The saved level and its newer autosave, which has one more object.
Invoke-Aqua make -Commands 'select plinth','sound Runtime/assets/hum.wav','save'
$saved=(Read-Text "$root/Studio.level").Replace('"Runtime/assets/','"../Runtime/assets/')
Invoke-Aqua more -Commands 'spawn box','save'
$newer=(Read-Text "$root/Studio.level").Replace('"Runtime/assets/','"../Runtime/assets/')
if($newer -notmatch '"Box'){throw 'No box to recover'}
Copy-Item "$root/Runtime/assets/hum.wav" "$game/Assets"
# A level in the folder of a project, with the sound that it uses there.
function Save-Pair($level,$sound,$folder='../'){
    foreach($v in @('',$saved),@('.autosave',$newer)){[IO.File]::WriteAllText("$level.level$($v[0])",$v[1].Replace('../Runtime/assets/hum.wav',$sound).Replace('"../','"'+$folder))}
    (Get-Item "$level.level").LastWriteTime=(Get-Date).AddMinutes(-5)
}
Save-Pair "$game/a" 'Assets/hum.wav'
Save-Pair "$game/b" 'Assets/hum.wav'
Save-Pair "$game/Assets/c" 'hum.wav' '../../'
foreach($name in 'Game','Lost'){"PROJECT1`n`"$name`"`n`"a.level`"" | Set-Content "$root/$name/$name.aqua-proj" -Encoding ascii}
# Nobody answers: the autosaves stay.
Invoke-Aqua wait "--ui-test --autosave-check --stop-recover --project Game --open `"$game/b.level`"" -Frame 30
foreach($at in 'a','b'){
    Assert-File $log "Found unsaved changes in $at\.level\.autosave"
    if(!(Test-Path "$game/$at.level.autosave")){throw "Opening $at deleted its autosave"}
}
Invoke-Aqua recover '--ui-test --autosave-check --project Game' -Frame 150
Assert-File "$game/a.level" '^"Box','"Assets/wind\.wav"' # The other tab knows the new name of the sound.
Assert-File "$game/Assets/c.level" '^"Box'
foreach($at in 'a','Assets/c'){if(Test-Path "$game/$at.level.autosave"){throw "Saving $at left its autosave"}}
if(!(Test-Path "$game/Assets/wind.wav") -or (Test-Path "$game/Assets/hum.wav")){throw 'The sound was not renamed'}
# A scene that never had a name has only its autosave.
Save-Pair "$lost/a" '../Runtime/assets/hum.wav'
Move-Item "$lost/a.level.autosave" "$lost/Untitled 1.level.autosave"
Invoke-Aqua lost '--project Lost' -Clicks 'Recover|Save'
Assert-File $log 'Recovered Untitled 1\.level\.autosave'
Assert-File "$lost/Untitled 1.level" '^"Box'
if(Test-Path "$lost/Untitled 1.level.autosave"){throw 'The autosave of the scene without a name stayed'}
# 900 balls in one place are too many contacts.
Invoke-Aqua crowd -Commands 'select copper','repeat 900 0 0 0','play'
Assert-File $log 'Play stopped: Physics capacity exceeded'
# A fault, and the end that the graphics driver makes, leave a report for a person and one for Visual Studio. No window waits for an answer here.
foreach($way in @{command='crash';fault='c0000005'},@{command='crash abort';fault='e0000002'}){
    Remove-Item "$root/Crashes" -Recurse -ErrorAction SilentlyContinue
    $crash=Start-Aqua crash -Commands $way.command
    if(!$crash.process.WaitForExit($limit*1000)){Stop-Test "AQUA did not end after $($way.command)"}
    if(!$crash.process.ExitCode){throw "AQUA had no fault after $($way.command)"}
    $report=@(Get-Item "$root/Crashes/crash-*.txt" -ErrorAction SilentlyContinue)
    if($report.Count -ne 1){throw "No crash report after $($way.command)"}
    Assert-File $report[0].FullName "\AAQUA stopped by the fault $($way.fault) in ",'Main was in: .*the command crash','(?m)^  AQUA\.exe\+[0-9a-f]+ \S+.*main\.cpp:\d+','(?m)^  kernel32\.dll\+[0-9a-f]+ BaseThreadInitThunk','Starting on'
    if([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($report[0].FullName.Replace('.txt','.dmp')),0,4) -ne 'MDMP'){throw 'No dump for Visual Studio'}
    Assert-File $log "stopped by the fault $($way.fault)"
}
# Three that stop at the same time do not write over each other.
Remove-Item "$root/Crashes" -Recurse -ErrorAction SilentlyContinue
$three=1..3 | ForEach-Object {Start-Aqua "crash$_" -Commands 'crash'}
foreach($crash in $three){if(!$crash.process.WaitForExit($limit*1000)){Stop-Test 'AQUA did not end after three crashes'}}
$reports=@(Get-Item "$root/Crashes/crash-*.txt")
if($reports.Count -ne 3 -or @(Get-Item "$root/Crashes/crash-*.dmp" | Where-Object Length -gt 1000).Count -ne 3){throw "Three crashes left $($reports.Count) reports"}
foreach($report in $reports){Assert-File $report.FullName '\AAQUA stopped by the fault c0000005 in '}
'Autosave recovery at every way to open and of a scene without a name, renamed sound in another tab, a failed simulation and a crash report passed'
