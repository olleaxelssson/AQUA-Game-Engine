# Undo of Apply to prefab also gives the file back. Entries of a cutscene are copied and moved together. A group in a story
# keeps its steps. The hub gives a project a new name, deletes one, and offers a lost scene when no project is open. Keys of an
# animation are copied, moved and deleted together, and an object gets its own copy of the file. Several objects are dragged,
# changed, lined up and grouped together, the list scrolls below a drag, and a kept view comes back.
. "$PSScriptRoot/Testing.ps1"
$examples="$EngineRoot/Projects/Examples"
$particles=@{Game=$examples;Level='Particles'}
# With a cutscene, and an animation that two objects share.
Copy-Item $examples "$root/Lift" -Recurse
$file="$root/Lift/Levels/Particles.level"
[IO.File]::WriteAllText($file,(Read-Text $file).Replace("COMPONENTS 3`n","COMPONENTS 5`n2 Animator 0`n3 Animator 0`n").Replace("FILES 1`n","FILES 3`n2 0 `"../Assets/Lift.anim`"`n3 0 `"../Assets/Lift.anim`"`n"))
$keys="length 4`nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 smooth`nkey 0.5 move 0 1 0 turn 0 0 0 scale 1 1 1 smooth`nkey 1 move 0 2 0 turn 0 0 0 scale 1 1 1 hold`n"
[IO.File]::WriteAllText("$root/Lift/Assets/Lift.anim",$keys)
[IO.File]::WriteAllText("$root/Lift/test.sequence","length 10`nshot 0 eye 0 2 -8 look 0 1 0 fov 60`nfade 1 1`nfade 2 0`nevent 3 bell`n")
[IO.File]::WriteAllText("$root/Lift/round.sequence","length 3`nshot 0 eye 0 2 -8 look 0 1 0 fov 60`nfade 1 1`nfade 2 0`n")
$lift=@{Game="$root/Lift";Level='Particles'}
foreach($name in 'hub','gone'){ # The hub knows a project.
    New-Home "$root/$name"
    Copy-Item $examples "$root/$name/Examples" -Recurse
    "RECENT1`n`"$root/$name/Examples`" `"Examples`" 1700000000" | Set-Content "$root/$name/Studio.projects" -Encoding ascii
}
New-Home "$root/lost"
Copy-Item "$examples/Levels/Keys.level" "$root/lost/Untitled 1.level.autosave"
Write-Game "$root/Long" (0..99 | ForEach-Object {Format-Object "O$_" "$_ 1 0"})
$long=@{Game="$root/Long"}
$apply='select "Lamp 1"','component Spin y 7'
$two='row:3|ctrl:row:7'
Wait-Runs @(
    Start-Aqua applied -Game $examples -Level Prefabs -Commands $apply -Clicks 'object menu|apply prefab|Save'
    Start-Aqua undone -Game $examples -Level Prefabs -Commands $apply -Clicks 'object menu|apply prefab|Undo|Save'
    Start-Aqua cut -Game "$root/Lift" -Commands 'cutscene test.sequence' -Clicks 'cut 4 0|ctrl:cut 5 0|key:ctrl+C|ruler|key:ctrl+V|slide:cut 4 2|cut save'
    Start-Aqua shape -Game "$root/Lift" -Commands 'cutscene round.sequence' -Clicks 'cut 4 0|cut shape|cut shape 2|cut side|The top|cut 4 1|cut shape|cut shape 1|cut around|object Ice ball|ruler|cut preview|cut save'
    Start-Aqua group -Game $examples -Level Story -Commands 'select Story' -Clicks 'tools|story|story show all|story step 5|story + Group|story show all|slide:story step 15|Save'
    Start-Aqua hub '--hub' -Folder "$root/hub" -Clicks 'right:project:Examples|rename project|type:New name'
    Start-Aqua lost '--hub' -Folder "$root/lost" -Clicks 'leave hub|Recover|Save'
    Start-Aqua gone '--hub' -Folder "$root/gone" -Clicks 'right:project:Examples|delete project|delete project folder'
    Start-Aqua keys @lift -Commands 'select Wall' -Clicks 'tools|animator|anim key 1|ctrl:anim key 2|key:ctrl+C|anim ruler|key:ctrl+V|slide:anim key 4'
    Start-Aqua flow @lift -Commands 'select Wall' -Clicks 'tools|animator|anim key 1|anim way|anim flow|Save'
    Start-Aqua own @lift -Commands 'select Wall' -Clicks 'tools|animator|anim own|anim key 0|ctrl:anim key 1|anim delete|Save'
    Start-Aqua snapped @particles -Commands 'select Anvil','focus' -Clicks 'Move|snap|slide:gizmo|Save'
    Start-Aqua grid @particles -Commands 'select Anvil','focus' -Clicks 'ctrl:value x|type:0.1|ctrl:value z|type:4.1|Move|snap|snap settings|snap grid|Move|slide:gizmo|Save'
    Start-Aqua pair @particles -Clicks "$two|Move|slide:gizmo|Save"
    Start-Aqua share @particles -Clicks "$two|body|slide:friction|Save"
    Start-Aqua near @long -Clicks 'line:row:0>rows end|Save'
    Start-Aqua far @long -Clicks 'drag:row:0>rows end|held:rows end|held:rows end|held:rows end|rows end|Save'
    Start-Aqua grouped @particles -Clicks 'row:4|ctrl:row:6|key:ctrl+G|Save'
    Start-Aqua arrange @particles -Clicks 'Save' -Commands 'goto 3 0 -20','viewpoint 1 keep','goto 9 9 9','viewpoint 1','spawn box','select Smoke','component Lamp','select t:Particles','align y','spread x','users Assets/Puff.png','component Spin y 7','select t:Lamp','component Camera'
)
function Get-Changed($run){ # The prefabs that are not as in the examples.
    foreach($f in Get-ChildItem $examples -Recurse -Filter *.prefab){if((Get-FileHash $f.FullName).Hash -ne (Get-FileHash $f.FullName.Replace((Get-Item $examples).FullName,"$root/$run/Game")).Hash){$f.Name}}
}
if(@(Get-Changed applied).Count -ne 1){throw 'Apply to prefab did not write one file'}
if(Get-Changed undone){throw "Undo left another $(Get-Changed undone)"}
function Get-Numbers($file,$pattern){@([regex]::Matches((Read-Text "$root/$file"),"(?m)^$pattern") | ForEach-Object {,[double[]]@($_.Groups | Select-Object -Skip 1 | ForEach-Object Value)})}
$fades=@(Get-Numbers cut/Game/test.sequence 'fade (\S+) \S+')
$cues=@(Get-Numbers cut/Game/test.sequence 'event (\S+) bell')
if($fades.Count -ne 3 -or $cues.Count -ne 2 -or $fades[0][0] -ne 1 -or $cues[0][0] -ne 3){throw "The copies are wrong: $fades and $cues"}
if(!(Test-Near $cues[1][0] ($fades[2][0]+2) .011) -or $fades[2][0] -le 5.1){throw "The copies did not move together: $fades and $cues"}
$was,$now=foreach($run in 'cut','group'){@{step=(Get-Numbers "$run/Game/Stories/Gate.story" 'node 5 \S+ (\S+) (\S+)')[0];other=(Get-Numbers "$run/Game/Stories/Gate.story" 'node 1 \S+ (\S+) (\S+)')[0]}}
Assert-File "$root/group/Game/Stories/Gate.story" '^node 15 group .*"Group"\nsize 480 260$'
if($now.step[0] -le $was.step[0]+5 -or $now.other[0] -ne $was.other[0]){throw 'The group did not take its step along'}
Assert-File "$root/hub/Examples/Examples.aqua-proj" '\APROJECT1\n"New name"\n'
Assert-File "$root/hub/Studio.projects" '"New name" 1700000000'
if(!(Test-Path "$root/lost/Untitled 1.level") -or (Test-Path "$root/lost/Untitled 1.level.autosave")){throw 'The lost scene was not recovered without a project'}
if(Test-Path "$root/gone/Examples"){throw 'The project was not deleted'}
Assert-File "$root/gone/Studio.projects" $null 'Examples"'
# The words of an object after its name, model and texture: place 0 to 2, color 9 to 11, friction 16, parent 20.
function Get-Row($run,$name){
    $file=if($run){"$root/$run/Game/Levels/Particles.level"}else{"$examples/Levels/Particles.level"}
    if((Read-Text $file) -notmatch "(?m)^`"$name`" `"[^`"]*`" `"[^`"]*`" (.+)$"){throw "No $name in $file"}
    $Matches[1] -split ' '
}
Assert-File "$root/shape/Game/round.sequence" 'fade 1 1 sweep from top$','fade 2 0 circle on "Ice ball"$'
$flowing=@([regex]::Matches((Read-Text (Get-ChildItem "$root/flow/Game" -Recurse -Filter *.anim | Select-Object -First 1).FullName),'(?m) curve .*$')).Count
if($flowing -ne 2){throw "Do not stop made $flowing curves in place of two"}
function Get-Moved($run,$name){$a=Get-Row '' $name;$b=Get-Row $run $name;0..2 | ForEach-Object {[double]$b[$_]-[double]$a[$_]}}
$by=Get-Moved snapped Anvil
if(!($by | Where-Object {[Math]::Abs($_) -gt .2}) -or ($by | Where-Object {!(Test-Near ($_*4) ([Math]::Round($_*4)) .001)})){throw "The drag did not snap: $by"}
$at=(Get-Row grid Anvil)[0..2];$was=.1,.5,4.1 # On the grid along the ways that it moved, and as it was along the others.
$off=0..2 | Where-Object {!(Test-Near $at[$_] $was[$_] 1e-4) -and !(Test-Near ([double]$at[$_]*4) ([Math]::Round([double]$at[$_]*4)) .001)}
if($off -or !(0..2 | Where-Object {!(Test-Near $at[$_] $was[$_] .1)})){throw "The drag did not end on the grid: $at"}
# At the edge of the list the drag scrolls, so the object lands in one that was out of view.
$near,$far=foreach($run in 'near','far'){
    $rows=@([regex]::Matches((Read-Text "$root/$run/Game/Levels/Room.level"),'(?m)^"O(\d+)" "[^"]*" "[^"]*" (.+)$'))
    $in=($rows | Where-Object {$_.Groups[1].Value -eq '0'}).Groups[2].Value.Trim().Split(' ')[20]
    if([int]$in -lt 0){throw "The drag $run gave no parent"}
    [int]$rows[[int]$in].Groups[1].Value
}
if($far -lt $near+4){throw "The list did not scroll: $near and $far"}
$a=Get-Moved pair Chimney;$b=Get-Moved pair Basin
if((Test-Near $a[0] 0 .1) -or (0..2 | Where-Object {!(Test-Near $a[$_] $b[$_] .001)}) -or ((Get-Moved pair Anvil) | Where-Object {$_})){throw "The two did not move together: $a and $b"}
$a,$b,$c=foreach($name in 'Chimney','Basin','Anvil'){,(Get-Row share $name)}
if([double]$a[16] -lt .7 -or $a[16] -ne $b[16] -or [double]$c[16] -gt .601 -or $a[10] -eq $b[10]){throw "The friction is not shared: $($a[16]) and $($b[16])"}
$a,$b,$c=foreach($name in 'Smoke','Sparks','Anvil'){(Get-Row grouped $name)[20]}
if($a -ne $b -or $a -eq '-1' -or $c -ne '-1'){throw "The two are not in the group: $a and $b"}
$a,$b,$c=foreach($name in 'Smoke','Sparks','Fountain'){,(Get-Row arrange $name)}
if($b[1] -ne $a[1] -or $c[1] -ne $a[1] -or !(Test-Near ([double]$b[0]*2-$a[0]) $c[0] .001)){throw 'The three are not in line'}
# The selection by a file and by a component, and the view.
Assert-File "$root/arrange/Game/Levels/Particles.level" '^4 Spin ','^4 Camera ','^"[^"]+" "@box" "" 3 0 -20 ' '^[68] (Spin|Camera) '
$key='key (\S+) move \S+ (\S+)'
$made=@(Get-Numbers keys/Game/Assets/Lift.anim $key)
if($made.Count -ne 5 -or $made[1][0] -ne .5 -or $made[2][0] -ne 1 -or $made[3][1] -ne 1 -or $made[4][1] -ne 2 -or !(Test-Near $made[4][0] ($made[3][0]+.5) .011) -or $made[3][0] -le 2){throw "Wrong keys: $made"}
if((Read-Text "$root/own/Game/Assets/Lift.anim") -ne $keys -or @(Get-Numbers own/Game/Animations/Wall.anim $key).Count -ne 1){throw 'The object has no own copy'}
Assert-File "$root/own/Game/Levels/Particles.level" 'Animations/Wall\.anim'
'Undo of a prefab file, copied cutscene entries, a group in a story, several objects at once, a new name for a project, a deleted one, keys and own copies of an animation and a lost scene without a project passed'
