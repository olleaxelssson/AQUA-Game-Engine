# The editor with the built-in steps of --ui-test, the project hub, closing with unsaved work, and a picture on each graphics API.
. "$PSScriptRoot/Testing.ps1"
$limit=20
function Assert-Lines($file,$want){
    $have=(Get-Content "$root/$file") -join ','
    if($have -ne $want){throw "$file is not as expected: $have"}
}
$log="$root/Studio.log"
Invoke-Aqua d3d11 '--ui-test' -Frame 532
Assert-Lines Studio.scale '125'
Assert-File "$root/Highland.scene" '^HIGHLAND2 '
Assert-Lines ray.log '1 1' # A physics hit and contacts.
Assert-Lines tools.log '125 1 1 0 14' # Settings, the physics debugger, and the scene is back.
Assert-Lines workspace.log '312 0 14 2 0,332 1 14 2 1,342 0 14 2 0,360 0 1 2 0,370 0 14 2 0'
# The Project panel shows every asset in the folder.
$assets=@(Get-ChildItem "$EngineRoot/Runtime/assets" -File | Where-Object {$_.Extension -in '.level','.glb','.gltf','.obj','.ppm','.png','.wav','.mp3','.prefab','.material'}).Count
Assert-Lines ui.log "10 11 0 0 1 $assets 0,16 10 0 0 1 $assets 0,22 11 0 0 1 $assets 0,28 11 1 0 1 $assets 0,34 11 1 0 1 $assets 0,40 11 1 1 1 $assets 0,70 11 1 0 1 $assets 0,85 12 1 0 1 $assets 0,96 12 1 0 2 $assets 0,102 14 1 0 2 $assets 0,108 12 1 0 1 $assets 0,120 12 1 0 4 $assets 0,127 12 1 0 3 $assets 0,150 12 1 0 3 2 3,160 12 1 0 3 2 3,175 14 1 0 1 2 5,215 14 1 0 1 1 5,245 14 1 0 1 0 5,256 0 1 0 1 0 0,272 1 1 0 1 0 0,277 14 1 0 1 0 5,290 14 1 0 1 0 5"
Assert-File "$root/Studio.level" 'steel.material','"Runtime/assets/crate\.prefab"','Copper copy','beacon.glb#mesh1.0' 'steel-crate' # The prefab has its new name.
if(!(Test-Path "$root/Runtime/assets/crate.prefab.meta") -or (Test-Path "$root/Runtime/assets/steel-crate.prefab.meta")){throw 'Asset ID did not move with the prefab'}
if((Test-Path "$root/Runtime/assets/steel.material") -or (Test-Path "$root/Runtime/assets/steel.material.meta")){throw 'Deleted material is still there'}
Assert-File $log 'Deleted steel\.material, used by: Runtime/assets/crate\.prefab, Studio\.level, the open level','Closed Untitled 1\.level','Rendered preview crystal\.obj','Rendered preview steel-crate\.prefab'
# Project hub: create "Test Game" from the sample, return to the hub, reopen it, close the window, remove it from the list.
Remove-Item "$root/ui.log"
Invoke-Aqua hub '--ui-test --hub' -Frame 90
Assert-Lines ui.log '4 14 0 0 0 0 0,34 10 0 0 1 0 0,46 10 0 0 0 1 1,60 10 0 0 1 0 0,90 14 0 0 0 0 0'
Assert-Lines scale.log '125' # Also after a new start.
$game='Projects/Test Game'
foreach($f in 'Assets/Models/beacon.glb','Assets/Models/crystal.obj.meta','Assets/Textures/grid.ppm','Assets/Prefabs/crate.prefab'){if(!(Test-Path "$root/$game/$f")){throw "New project has no $f"}}
Assert-Lines "$game/Test Game.aqua-proj" 'PROJECT1,"Test Game","Levels/Main.level"'
Assert-File "$root/$game/Levels/Main.level" $null 'Runtime/assets'
Assert-Lines Studio.projects 'RECENT1'
if(@(Select-String -SimpleMatch 'Opened project Test Game' $log).Count -ne 2){throw 'Project did not open twice'}
Assert-File $log 'Closed project Test Game'
# Closing the window with unsaved work in two tabs asks for each. Every answer, also Cancel after the first tab.
$cases=@{name='save';clicks='save changes|save changes';closed=$true;boxes=2},@{name='drop';clicks="Don't save|Don't save";closed=$true;boxes=0},@{name='cancel';clicks='save changes|keep open';closed=$false;boxes=1}
$box='right:below the rows|3D object|+ Box'
Wait-Runs @(foreach($c in $cases){Start-Aqua $c.name '--hub' -Folder "$root/$($c.name)" -Clicks "new project|create project|$box|new tab|$box|close window|$($c.clicks)" -Frame 150}) -Seconds 30
foreach($c in $cases){
    $said=Read-Text "$root/$($c.name)/Studio.log"
    if($said -match ' error ' -or ($said -match 'Closed project') -ne $c.closed){throw "Close, $($c.name): $said"}
    $boxes=@(Get-ChildItem "$root/$($c.name)/Projects/My Project" -Recurse -Filter *.level | Select-String '"Box"').Count
    if($boxes -ne $c.boxes){throw "Close, $($c.name): $boxes levels have the box"}
}
# Without the hub the same questions come before the program ends. It ends by itself, or goes on to its picture.
$answers=@{name='save';click='save changes';saved=$true;stays=$false},@{name='drop';click="Don't save";saved=$false;stays=$false},@{name='cancel';click='keep open';saved=$false;stays=$true}
foreach($a in $answers){New-Home "$root/leave-$($a.name)"}
Wait-Runs @(foreach($a in $answers){$at="$root/leave-$($a.name)";Start-Run "leave-$($a.name)" $aqua $at "--d3d11 --screenshot `"$at/end`" --screenshot-frame 400 --ui-test --clicks `"$box|close window|$($a.click)`"" "$at/Studio.log" $(if($a.stays){"$at/end.tga"})}) -Seconds 30
foreach($a in $answers){
    $at="$root/leave-$($a.name)"
    if((Test-Path "$at/end.tga") -ne $a.stays){throw "Leave, $($a.name): it $(if($a.stays){'ended'}else{'went on'})"}
    if((@(Get-ChildItem $at -Filter *.level | Select-String '"Box"').Count -gt 0) -ne $a.saved){throw "Leave, $($a.name): the box is $(if($a.saved){'lost'}else{'saved'})"}
}
# The hub draws the first level of each project. A project that is gone does not stop it.
Add-Content "$root/save/Studio.projects" "`"$root/gone`" `"Gone`" 1"
Wait-Runs (Start-Aqua hub '--hub' -Folder "$root/save" -Clicks 'settings|settings done' -Frame 300) -Seconds 30
Assert-File "$root/save/Studio.log" 'Rendered preview My Project' ' (error|warn) .*'
Invoke-Aqua vk -Api vk -Frame 290
Invoke-Aqua gl '--simulate' -Api gl -Frame 290
'Studio edit, undo, redo, move tool, save, play, stop, content import, multiple selection, shortcuts, content search, shared material, prefab placement, asset rename, asset delete, scene tabs, UI scaling, Highland round trip, raycast, contacts, command palette, viewport restore, hierarchy search, project hub, previews, reload and simulation passed'
