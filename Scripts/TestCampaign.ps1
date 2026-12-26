# Makes a campaign with three new courses and plays all four to the end. Then the course and music tools change it, and a second
# game crashes and goes on from a checkpoint.
. "$PSScriptRoot/Testing.ps1"
$limit=90
$project='Projects/Flux Run'
$game="$root/$project"
New-Item "$game/Assets" -ItemType Directory -Force | Out-Null
Copy-Item "$PSScriptRoot/Data/Flux Run/*" $game -Recurse
function Invoke-Check($name,$frame,$flags){Invoke-Aqua $name "--ui-test --project `"$project`" $flags" -Frame $frame}
Invoke-Check menu 158 '--campaign-author'
if(!(Test-Path "$game/game.campaign") -or (Get-ChildItem "$game/Levels/*.level").Count -ne 4){throw 'Course authoring failed'}
if((Get-ChildItem "$game/Assets/Audio/Campaign/*.wav").Count -ne 8){throw 'Sound export failed'}
Invoke-Check finish 2440 '--play --campaign-check'
Assert-File "$root/campaign.log" ' 1 0 2 0 ',' 0 0 3 6 ',' 1 0 3 7 ',' 2 0 3 8 ',' 3 0 3 9 ' # The crash and the four finishes.
Assert-File "$root/effects.log" ('Menu','Launch','Pickup','Crash','Retry','Pause','Finish','Finale' | ForEach-Object {"^$_ [1-9]"})
$sounds=Get-Content "$root/effects.log"
if(@($sounds -match '^Pickup ').Count -ne 30){throw 'Expected one sound per pickup'}
if($sounds -match ' 0$'){Write-Warning 'No audio device for one or more cues'}
Remove-Item "$root/*.log"
Invoke-Check music 270 '--director-check'
foreach($level in Get-ChildItem "$game/Levels/*.level"){
    Assert-File $level.FullName '^LEVEL11 '
    foreach($part in 'Shield','Boost','Sweeper','Checkpoint'){
        if(@(Select-String "^`"$part`"" $level.FullName).Count -ne 2){throw "Incorrect count for $part in $level"}
    }
}
$tracks=Get-ChildItem "$game/Assets/Audio/Soundtrack/*.wav"
if($tracks.Count -ne 4 -or ($tracks | Where-Object Length -lt 500000)){throw 'Invalid soundtrack export'}
Invoke-Check recovery 2630 '--play --campaign-check --recovery-check'
Assert-File "$root/playback.log" 'SHIELD BLOCKED A HIT','SPEED BOOST','CHECKPOINT SAVED','CHECKPOINT RESTORED',' 3 3 9 '
$log=Get-Content "$root/playback.log"
$crash=($log -match '^440 ')[0].Split(' ')
$respawn=($log -match '^450 ')[0].Split(' ')
if($crash[2] -ne '2' -or $respawn[2] -ne '1' -or $respawn[3] -ne '2' -or [double]$respawn[4] -ge [double]$crash[4] -or [double]$respawn[5] -lt ([double]$crash[5]+2) -or [double]$respawn[7] -le 0){throw 'Checkpoint restore failed'}
Assert-File "$root/music.log" '^0 ','^1 ','^2 ','^3 '
if((Get-Content "$root/music.log") -match ' -1 '){Write-Warning 'Audio hardware did not accept a track'}
'Campaign and course authoring, music, export, reload, crash, retry, pause, menu navigation, all 30 pickups, checkpoint recovery and four finishes passed twice'
