# Undo of Apply to prefab also gives the file back. Entries of a cutscene are copied and moved together. A group in a story
# keeps its steps. The hub gives a project a new name, deletes one, and offers a lost scene when no project is open. Keys of an
# animation are copied, moved and deleted together, and an object gets its own copy of the file. Several objects are dragged,
# changed, lined up and grouped together, and a kept view comes back.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
$jobs=@()
function Start-Studio($name,$frame,$flags,$commands,$change){
    $cwd="$root/$name"
    New-Item "$cwd/Runtime","$cwd/Projects" -ItemType Directory -Force | Out-Null
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$cwd/Runtime" -Recurse
    Copy-Item "$EngineRoot/Projects/Examples" "$cwd/Projects" -Recurse
    New-Item "$cwd/.studio-test" -ItemType File | Out-Null
    if($change){& $change $cwd}
    if($commands){$commands | Set-Content "$cwd/do.txt" -Encoding ascii;$flags+=' --run ../../do.txt'}
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $cwd -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --screenshot picture --screenshot-frame $frame --ui-test $flags"
    $null=$p.Handle # Keeps the exit code readable.
    $script:jobs+=@{name=$name;process=$p}
}
$examples='--project Projects/Examples/Examples.aqua-proj'
$apply='select "Lamp 1"','component Spin y 7'
Start-Studio applied 60 "$examples --open Levels/Prefabs.level --clicks `"object menu|apply prefab|Save`"" $apply
Start-Studio undone 80 "$examples --open Levels/Prefabs.level --clicks `"object menu|apply prefab|Undo|Save`"" $apply
$cut="length 10`nshot 0 eye 0 2 -8 look 0 1 0 fov 60`nfade 1 1`nfade 2 0`nevent 3 bell`n"
Start-Studio cut 130 "$examples --clicks `"cut 4 0|ctrl:cut 5 0|key:ctrl+C|ruler|key:ctrl+V|slide:cut 4 2|cut save`"" 'cutscene test.sequence' {param($cwd) [IO.File]::WriteAllText("$cwd/Projects/Examples/test.sequence",$cut)}
Start-Studio group 130 "$examples --open Levels/Story.level --clicks `"tools|story|story show all|story step 5|story + Group|story show all|slide:story step 15|Save`"" 'select Story'
Start-Studio hub 90 '--hub --clicks "right:project:Examples|rename project|type:New name"' $null {param($cwd) "RECENT1`n`"$($cwd.Replace('\','/'))/Projects/Examples`" `"Examples`" 1700000000" | Set-Content "$cwd/Studio.projects" -Encoding ascii}
Start-Studio lost 110 '--hub --clicks "leave hub|Recover|Save"' $null {param($cwd) Copy-Item "$cwd/Projects/Examples/Levels/Keys.level" "$cwd/Untitled 1.level.autosave"}
Start-Studio gone 90 '--hub --clicks "right:project:Examples|delete project|delete project folder"' $null {param($cwd) "RECENT1`n`"$($cwd.Replace('\','/'))/Projects/Examples`" `"Examples`" 1700000000" | Set-Content "$cwd/Studio.projects" -Encoding ascii}
$keys="length 4`nkey 0 move 0 0 0 turn 0 0 0 scale 1 1 1 smooth`nkey 0.5 move 0 1 0 turn 0 0 0 scale 1 1 1 smooth`nkey 1 move 0 2 0 turn 0 0 0 scale 1 1 1 hold`n"
$with={param($cwd)
    $file="$cwd/Projects/Examples/Levels/Particles.level"
    [IO.File]::WriteAllText("$cwd/Projects/Examples/Assets/Lift.anim",$keys)
    $text=[IO.File]::ReadAllText($file).Replace("COMPONENTS 3`r`n","COMPONENTS 3`n").Replace("COMPONENTS 3`n","COMPONENTS 5`n2 Animator 0`n3 Animator 0`n").Replace("FILES 1`r`n","FILES 1`n").Replace("FILES 1`n","FILES 3`n2 0 `"../Assets/Lift.anim`"`n3 0 `"../Assets/Lift.anim`"`n")
    [IO.File]::WriteAllText($file,$text)
}
$anim="$examples --open Levels/Particles.level --clicks `"tools|animator|"
Start-Studio keys 160 "$($anim)anim key 1|ctrl:anim key 2|key:ctrl+C|anim ruler|key:ctrl+V|slide:anim key 4`"" 'select Wall' $with
Start-Studio own 110 "$($anim)anim own|anim key 0|ctrl:anim key 1|anim delete|Save`"" 'select Wall' $with
$two="$examples --open Levels/Particles.level --clicks `"row:3|ctrl:row:7|"
Start-Studio snapped 80 "$examples --open Levels/Particles.level --clicks `"Move|snap|slide:gizmo|Save`"" 'select Anvil','focus'
Start-Studio pair 90 "$($two)Move|slide:gizmo|Save`""
Start-Studio share 100 "$($two)body|slide:friction|Save`""
Start-Studio grouped 80 "$examples --open Levels/Particles.level --clicks `"row:4|ctrl:row:6|key:ctrl+G|Save`""
Start-Studio arrange 60 "$examples --open Levels/Particles.level --clicks Save" 'goto 3 0 -20','viewpoint 1 keep','goto 9 9 9','viewpoint 1','spawn box','select Smoke','component Lamp','select t:Particles','align y','spread x','users Assets/Puff.png','component Spin y 7','select t:Lamp','component Camera'
foreach($j in $jobs){
    if(!$j.process.WaitForExit(60000)){$j.process.Kill();throw "Studio did not finish: $($j.name)"}
    if($j.process.ExitCode){throw "Studio failed: $($j.name). $(Get-Content "$root/$($j.name)/Studio.log" -Tail 3)"}
}
function Get-Text($file){[IO.File]::ReadAllText("$root/$file").Replace("`r",'')}
function Test-Same($a,$b){(Get-FileHash $a).Hash -eq (Get-FileHash $b).Hash}
$prefab=@(Get-ChildItem "$EngineRoot/Projects/Examples" -Recurse -Filter *.prefab)
$written=@($prefab | Where-Object {!(Test-Same $_.FullName $_.FullName.Replace($EngineRoot,"$root/applied"))})
if($written.Count -ne 1){throw 'Apply to prefab did not write one file'}
foreach($f in $prefab){if(!(Test-Same $f.FullName $f.FullName.Replace($EngineRoot,"$root/undone"))){throw "Undo left another $($f.Name)"}}
$made=Get-Text 'cut/Projects/Examples/test.sequence'
$fades=@([regex]::Matches($made,'(?m)^fade (\S+) (\S+)') | ForEach-Object {[double]$_.Groups[1].Value})
$cues=@([regex]::Matches($made,'(?m)^event (\S+) bell') | ForEach-Object {[double]$_.Groups[1].Value})
if($fades.Count -ne 3 -or $cues.Count -ne 2 -or $fades[0] -ne 1 -or $cues[0] -ne 3){throw "The copies are wrong:`n$made"}
if([Math]::Abs($cues[1]-$fades[2]-2) -gt .011 -or $fades[2] -le 5.1){throw "The copies did not move together:`n$made"}
$was=Get-Text 'cut/Projects/Examples/Stories/Gate.story';$now=Get-Text 'group/Projects/Examples/Stories/Gate.story'
$place={param($t,$id) [void]($t -match "(?m)^node $id \S+ (\S+) (\S+)");[double]$Matches[1];[double]$Matches[2]}
$a=& $place $was 5;$b=& $place $now 5;$c=& $place $was 1;$d=& $place $now 1
if($now -notmatch '(?m)^node 15 group .*"Group"\nsize 480 260$' -or $b[0] -le $a[0]+5 -or $c[0] -ne $d[0]){throw "The group did not take its step along"}
if((Get-Text 'hub/Projects/Examples/Examples.aqua-proj') -notmatch '^PROJECT1\n"New name"\n' -or (Get-Text 'hub/Studio.projects') -notmatch '"New name" 1700000000'){throw 'The project has no new name'}
if(!(Test-Path "$root/lost/Untitled 1.level") -or (Test-Path "$root/lost/Untitled 1.level.autosave")){throw 'The lost scene was not recovered without a project'}
if((Test-Path "$root/gone/Projects/Examples") -or (Get-Text 'gone/Studio.projects') -match 'Examples'){throw 'The project was not deleted'}
$before=[IO.File]::ReadAllText("$EngineRoot/Projects/Examples/Levels/Particles.level").Replace("`r",'')
function Get-Row($text,$name){if($text -notmatch "(?m)^`"$name`" `"[^`"]*`" `"[^`"]*`" (.+)$"){throw "No $name in the level"};,@($Matches[1] -split ' ' | Select-Object -First 9 | ForEach-Object {[double]$_})}
function Get-Moved($file,$name){$a=Get-Row $before $name;$b=Get-Row (Get-Text $file) $name;,@(0..2 | ForEach-Object {$b[$_]-$a[$_]})}
$level='Projects/Examples/Levels/Particles.level'
$by=Get-Moved "snapped/$level" 'Anvil'
if(!($by | Where-Object {[Math]::Abs($_) -gt .2}) -or ($by | Where-Object {[Math]::Abs($_*4-[Math]::Round($_*4)) -gt .001})){throw "The drag did not snap: $by"}
$a=Get-Moved "pair/$level" 'Chimney';$b=Get-Moved "pair/$level" 'Basin'
if([Math]::Abs($a[0]) -lt .1 -or (0..2 | Where-Object {[Math]::Abs($a[$_]-$b[$_]) -gt .001}) -or ((Get-Moved "pair/$level" 'Anvil') | Where-Object {$_})){throw "The two did not move together: $a and $b"}
function Get-Line($file,$name){if((Get-Text $file) -notmatch "(?m)^`"$name`" .+$"){throw "No $name in $file"};$Matches[0] -split ' '}
$a=Get-Line "share/$level" 'Chimney';$b=Get-Line "share/$level" 'Basin';$c=Get-Line "share/$level" 'Anvil'
if([double]$a[19] -lt .7 -or $a[19] -ne $b[19] -or [double]$c[19] -gt .601 -or $a[13] -eq $b[13]){throw "The friction is not shared: $($a[19]) and $($b[19])"}
$a=Get-Line "grouped/$level" 'Smoke';$b=Get-Line "grouped/$level" 'Sparks'
if($a[23] -ne $b[23] -or $a[23] -eq '-1' -or (Get-Line "grouped/$level" 'Anvil')[23] -ne '-1'){throw "The two are not in the group: $($a[23]) and $($b[23])"}
$now=Get-Text "arrange/$level"
$at=@('Smoke','Sparks','Fountain' | ForEach-Object {,(Get-Row $now $_)})
if($at[1][1] -ne $at[0][1] -or $at[2][1] -ne $at[0][1] -or [Math]::Abs($at[1][0]*2-$at[0][0]-$at[2][0]) -gt .001){throw 'The three are not in line'}
if($now -notmatch '(?m)^4 Spin ' -or $now -notmatch '(?m)^4 Camera ' -or $now -match '(?m)^[68] (Spin|Camera) ' -or $now -notmatch '(?m)^"[^"]+" "@box" "" 3 0 -20 '){throw "The selection by file or component, or the view, is wrong:`n$now"}
function Get-Keys($file){@([regex]::Matches((Get-Text $file),'(?m)^key (\S+) move \S+ (\S+)') | ForEach-Object {,@([double]$_.Groups[1].Value,[double]$_.Groups[2].Value)})}
$made=@(Get-Keys 'keys/Projects/Examples/Assets/Lift.anim')
if($made.Count -ne 5 -or $made[1][0] -ne .5 -or $made[2][0] -ne 1 -or $made[3][1] -ne 1 -or $made[4][1] -ne 2 -or [Math]::Abs($made[4][0]-$made[3][0]-.5) -gt .011 -or $made[3][0] -le 2){throw "Wrong keys: $($made | ForEach-Object {$_ -join ' '})"}
$made=@(Get-Keys 'own/Projects/Examples/Animations/Wall.anim')
if((Get-Text 'own/Projects/Examples/Assets/Lift.anim') -ne $keys -or $made.Count -ne 1 -or (Get-Text 'own/Projects/Examples/Levels/Particles.level') -notmatch 'Animations/Wall\.anim'){throw 'The object has no own copy'}
'Undo of a prefab file, copied cutscene entries, a group in a story, several objects at once, a new name for a project, a deleted one, keys and own copies of an animation and a lost scene without a project passed'
