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
function Invoke-CampaignTest($name,$frame,$flags){
    $p=Start-Process "$engine/build/cmake/bgfx/Studio.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList ('--d3d11 --ui-test --project "Projects/Flux Run" --screenshot '+$name+' --screenshot-frame '+$frame+' '+$flags)
    if(!$p.WaitForExit(90000) -or $p.ExitCode -ne 0){throw "$name failed"}
}
Invoke-CampaignTest menu 158 '--campaign-author'
if(!(Test-Path "$game/game.campaign") -or (Get-ChildItem "$game/Levels/*.level").Count -ne 4){throw 'Course authoring failed'}
if((Get-ChildItem "$game/Assets/Audio/Campaign/*.wav").Count -ne 8){throw 'Sound export failed'}
Invoke-CampaignTest finish 2440 '--play --campaign-check'
$run=Get-Content "$root/campaign.log"
foreach($state in ' 1 0 2 0 ',' 0 0 3 6 ',' 1 0 3 7 ',' 2 0 3 8 ',' 3 0 3 9 '){
    if(!($run -match $state)){throw "Missing checkpoint $state"}
}
$sounds=Get-Content "$root/effects.log"
foreach($name in 'Menu','Launch','Pickup','Crash','Retry','Pause','Finish','Finale'){
    if(!($sounds -match "^$name [1-9]")){throw "Missing $name"}
}
if(@($sounds -match '^Pickup ').Count -ne 30){throw 'Expected one sound per pickup'}
if($sounds -match ' 0$'){Write-Warning 'No audio device for one or more cues'}
'Campaign authoring, export, reload, crash, retry, pause, menu navigation, all 30 pickups and four finishes passed'
