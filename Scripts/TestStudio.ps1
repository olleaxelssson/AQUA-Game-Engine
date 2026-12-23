$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
function Invoke-StudioCheck($api,$flags,$name=$api,$frame=290){
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--$api --screenshot $name --screenshot-frame $frame $flags"
    if(!$p.WaitForExit(20000) -or $p.ExitCode -ne 0){throw "Studio failed on $api"}
    if((Get-Item "$root/$name.tga").Length -lt 1000000){throw "Incomplete $name capture"}
}
Write-Output $root
Invoke-StudioCheck d3d11 '--ui-test' d3d11 532
if((Get-Content "$root/Studio.scale") -ne '125'){throw 'UI scale was not saved'}
if(!(Select-String '^HIGHLAND2 ' "$root/Highland.scene" -Quiet)){throw 'Highland save failed'}
if((Get-Content "$root/ray.log") -ne '1 1'){throw 'Expected a physics hit and contacts'}
if((Get-Content "$root/tools.log") -ne '125 1 1 0 14'){throw 'Settings, physics debugger or scene restore failed'}
$workspace=(Get-Content "$root/workspace.log") -join ','
if ($workspace -ne '312 0 14 2 0,332 1 14 2 1,342 0 14 2 0,360 0 1 2 0,370 0 14 2 0'){throw "Unexpected workspace state $workspace"}
$actual=(Get-Content "$root/ui.log") -join ','
if(-not (Select-String -Path "$root/Studio.level" -Pattern 'steel.material' -Quiet)){throw 'Saved level has no material link'}
if(-not (Select-String -Path "$root/Studio.level" -Pattern '"Runtime/assets/crate.prefab"' -SimpleMatch -Quiet) -or (Select-String -Path "$root/Studio.level" -Pattern 'steel-crate' -Quiet)){throw 'Saved level does not use the renamed prefab'}
if(-not (Test-Path "$root/Runtime/assets/crate.prefab.meta") -or (Test-Path "$root/Runtime/assets/steel-crate.prefab.meta")){throw 'Asset ID did not move with the prefab'}
# The Content panel shows every asset in the folder.
$assets=@(Get-ChildItem "$EngineRoot/Runtime/assets" -File | Where-Object {$_.Extension -in '.level','.glb','.gltf','.obj','.ppm','.png','.wav','.mp3','.prefab','.material'}).Count
if($actual -ne "10 11 0 0 1 $assets 0,16 10 0 0 1 $assets 0,22 11 0 0 1 $assets 0,28 11 1 0 1 $assets 0,34 11 1 0 1 $assets 0,40 11 1 1 1 $assets 0,70 11 1 0 1 $assets 0,85 12 1 0 1 $assets 0,96 12 1 0 2 $assets 0,102 14 1 0 2 $assets 0,108 12 1 0 1 $assets 0,120 12 1 0 4 $assets 0,127 12 1 0 3 $assets 0,150 12 1 0 3 2 3,160 12 1 0 3 2 3,175 14 1 0 1 2 5,215 14 1 0 1 1 5,245 14 1 0 1 0 5,256 0 1 0 1 0 0,272 1 1 0 1 0 0,277 14 1 0 1 0 5,290 14 1 0 1 0 5"){throw "Unexpected UI state $actual"}
if(!(Select-String -Quiet 'Copper copy' "$root/Studio.level")){throw 'Clone missing from save'}
if(!(Select-String -Quiet 'beacon.glb#mesh1.0' "$root/Studio.level")){throw 'glTF sample missing from save'}
if((Test-Path "$root/Runtime/assets/steel.material") -or (Test-Path "$root/Runtime/assets/steel.material.meta")){throw 'Deleted material is still there'}
if(!(Select-String -Quiet -SimpleMatch 'Deleted steel.material, used by: Runtime/assets/crate.prefab, Studio.level, the open level' "$root/Studio.log")){throw 'Delete did not list the users'}
if(!(Select-String -Quiet -SimpleMatch 'Closed Untitled 1.level' "$root/Studio.log")){throw 'Scene tab did not close'}
foreach($asset in 'crystal.obj','steel.material'){if(!(Select-String -Quiet -SimpleMatch "Rendered preview $asset" "$root/Studio.log")){throw "No preview for $asset"}}
# Project hub: create "Test Game" from the sample, return to the hub, reopen it, close the window, remove it from the list.
Remove-Item "$root/ui.log"
Invoke-StudioCheck d3d11 '--ui-test --hub' hub 90
$hub=(Get-Content "$root/ui.log") -join ','
if($hub -ne '4 14 0 0 0 0 0,34 10 0 0 1 0 0,46 10 0 0 0 1 1,60 10 0 0 1 0 0,90 14 0 0 0 0 0'){throw "Unexpected hub state $hub"}
if((Get-Content "$root/scale.log") -ne '125'){throw 'UI scale did not survive relaunch'}
$game="$root/Projects/Test Game"
foreach($f in 'Test Game.aqua-proj','Levels/Main.level','Assets/Models/beacon.glb','Assets/Models/crystal.obj.meta','Assets/Textures/grid.ppm','Assets/Prefabs/crate.prefab'){if(!(Test-Path "$game/$f")){throw "New project has no $f"}}
if((Get-Content "$game/Test Game.aqua-proj") -join ' ' -ne 'PROJECT1 "Test Game" "Levels/Main.level"'){throw 'Unexpected project file'}
if(Select-String -Quiet -SimpleMatch 'Runtime/assets' "$game/Levels/Main.level"){throw 'Project level points outside the project'}
if((Get-Content "$root/Studio.projects") -join ' ' -ne 'RECENT1'){throw 'Project was not removed from the list'}
if((Select-String -SimpleMatch 'Opened project Test Game' "$root/Studio.log").Count -ne 2){throw 'Project did not open twice'}
if(!(Select-String -Quiet -SimpleMatch 'Closed project Test Game' "$root/Studio.log")){throw 'Closing the window did not close the project'}
# Closing the window with unsaved work in two tabs asks for each. Every answer, also Cancel after the first tab.
$closed=foreach($r in @{name='save';clicks='save changes|save changes';closed=$true;boxes=2},@{name='drop';clicks="Don't save|Don't save";closed=$true;boxes=0},@{name='cancel';clicks="save changes|keep open";closed=$false;boxes=1}){
    $r.cwd="$root/$($r.name)"
    New-Item "$($r.cwd)/Runtime" -ItemType Directory | Out-Null
    New-Item "$($r.cwd)/.studio-test" -ItemType File | Out-Null
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$($r.cwd)/Runtime" -Recurse
    $r.process=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $r.cwd -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --hub --ui-test --screenshot aqua --screenshot-frame 150 --clicks `"new project|create project|right:below the rows|3D object|+ Box|new tab|right:below the rows|3D object|+ Box|close window|$($r.clicks)`""
    $null=$r.process.Handle
    $r
}
foreach($r in $closed){
    if(!$r.process.WaitForExit(30000) -or $r.process.ExitCode -ne 0){throw "Close, $($r.name): AQUA failed"}
    $log=Get-Content "$($r.cwd)/Studio.log" -Raw
    if($log -match ' error ' -or ($log -match 'Closed project') -ne $r.closed){throw "Close, $($r.name): $log"}
    $boxes=@(Get-ChildItem "$($r.cwd)/Projects/My Project" -Recurse -Filter *.level | Select-String -Pattern '"Box"' ).Count
    if($boxes -ne $r.boxes){throw "Close, $($r.name): $boxes levels have the box"}
}
# The hub draws the first level of each project. A project that is gone does not stop it.
Add-Content "$root/save/Studio.projects" ('"'+("$root/gone" -replace '\\','/')+'" "Gone" 1')
$p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory "$root/save" -WindowStyle Hidden -PassThru -ArgumentList '--d3d11 --hub --ui-test --screenshot aqua --screenshot-frame 300 --clicks "settings|settings done"'
$null=$p.Handle
if(!$p.WaitForExit(30000) -or $p.ExitCode -ne 0){throw 'Hub pictures: AQUA failed'}
$log=Get-Content "$root/save/Studio.log" -Raw
if($log -notmatch 'Rendered preview My Project' -or $log -match ' (error|warn) '){throw "Hub pictures: $log"}
Invoke-StudioCheck vk ''
Invoke-StudioCheck gl '--simulate'
'Studio edit, undo, redo, move tool, save, play, stop, content import, multiple selection, shortcuts, content search, shared material, prefab placement, asset rename, asset delete, scene tabs, UI scaling, Highland round trip, raycast, contacts, command palette, viewport restore, hierarchy search, project hub, previews, reload and simulation passed'
