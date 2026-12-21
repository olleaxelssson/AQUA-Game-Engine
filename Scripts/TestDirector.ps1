$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot -Parent
$root=Join-Path $engine ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
$game=Join-Path $root 'Projects/Flux Run'
New-Item "$root/Runtime","$game/Levels","$game/Assets" -ItemType Directory -Force | Out-Null
Copy-Item "$engine/Runtime/shaders","$engine/Runtime/assets" "$root/Runtime" -Recurse
Copy-Item "$engine/Projects/Flux Run/project.engine" $game
Copy-Item "$engine/Projects/Flux Run/Levels/Main.level" "$game/Levels"
New-Item "$root/.studio-test" -ItemType File | Out-Null
Write-Output $root
function Invoke-DirectorTest($name,$frame,$flags){
    $p=Start-Process "$engine/build/cmake/bgfx/Studio.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList ('--d3d11 --ui-test --project "Projects/Flux Run" --screenshot '+$name+' --screenshot-frame '+$frame+' '+$flags)
    if(!$p.WaitForExit(90000) -or $p.ExitCode -ne 0){throw "$name failed"}
}
Invoke-DirectorTest menu 158 '--campaign-author'
Invoke-DirectorTest music 270 '--director-check'
$levels=Get-ChildItem "$game/Levels/*.level"
if($levels.Count -ne 4){throw 'Expected four stages'}
foreach($level in $levels){
    if(!(Select-String '^LEVEL11 ' $level.FullName -Quiet)){throw "No gameplay components in $level"}
    foreach($part in 'Shield','Boost','Sweeper','Checkpoint'){
        if(@(Select-String ('^"'+$part+'"') $level.FullName).Count -ne 2){throw "Incorrect count for $part"}
    }
}
$tracks=Get-ChildItem "$game/Assets/Audio/Soundtrack/*.wav"
if($tracks.Count -ne 4 -or ($tracks | Where-Object Length -lt 500000)){throw 'Invalid soundtrack export'}
Invoke-DirectorTest finish 2630 '--play --campaign-check --recovery-check'
$log=Get-Content "$root/playback.log"
foreach($event in 'SHIELD BLOCKED A HIT','SPEED BOOST','CHECKPOINT SAVED','CHECKPOINT RESTORED',' 3 3 9 '){
    if(!($log -match $event)){throw "Missing event $event"}
}
$crash=($log -match '^440 ')[0].Split(' ')
$respawn=($log -match '^450 ')[0].Split(' ')
if($crash[2] -ne '2' -or $respawn[2] -ne '1' -or $respawn[3] -ne '2' -or [double]$respawn[4] -ge [double]$crash[4] -or [double]$respawn[5] -lt ([double]$crash[5]+2) -or [double]$respawn[7] -le 0){throw 'Checkpoint restore failed'}
$music=Get-Content "$root/music.log"
foreach($index in 0..3){if(!($music -match "^$index ")){throw "Track $index was not requested"}}
if($music -match ' -1 '){Write-Warning 'Audio hardware did not accept a track'}
'Motion, shield, boost, checkpoint recovery, music authoring, export, transitions and campaign finish passed'
