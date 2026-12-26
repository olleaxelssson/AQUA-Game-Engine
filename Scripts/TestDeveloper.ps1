# Studio's developer tools and cutscene editor, driven through the UI, then render views on each graphics API.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
Write-Output $root
function Start-Studio($api,$name,$frame,$flags){
    Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--$api --screenshot $name --screenshot-frame $frame $flags"
}
function Wait-Studio($p,$name){
    if(!$p.WaitForExit(40000) -or $p.ExitCode -ne 0){throw "Studio failed: $name"}
    if((Get-Item "$root/$name.tga").Length -lt 1000000){throw "Incomplete $name capture"}
}
function Expect($path,$text){ if(!(Select-String -Quiet -SimpleMatch $text $path)){throw "$path has no: $text"} }
Wait-Studio (Start-Studio d3d11 forest 75 "--ui-test --forest-check --open Runtime/assets/Forest.level --run `"$EngineRoot/Scripts/Forest.txt`"") forest
$counts=Get-Content "$root/forest.log"
$texture=Get-Content "$root/texture.log"
if($texture[0] -ne '0' -or [math]::Abs([double]$texture[1]-100) -gt 3 -or $texture[2] -ne '0'){
    throw "Full texture distance slider or reset failed. Got $texture"
}
$grass=Get-Content "$root/grass.log"
$values=$grass[1] -split ' '
if($grass[0] -ne '100 1 1' -or $grass[2] -ne '100 1 1' -or [math]::Abs([int]$values[0]-50) -gt 2 -or
   [math]::Abs([double]$values[1]-1.625) -gt .05 -or [math]::Abs([double]$values[2]-1.625) -gt .05){
    throw "Grass sliders or reset failed. Got $grass"
}
if($counts[0] -ne '390 1 0' -or $counts[1] -notmatch '^([45]\d{3}) 1 0$' -or [math]::Abs([int]$Matches[1]-5000) -gt 100){
    throw "Expected a live tree count change without level edits. Got $counts"
}
@'
# Settings
fog 0.02
fog_height 12
fog
view 2
view 0
time_scale 0.5
time_scale 1
# Objects
select copper
spawn box
drop
repeat 3 2 0 0
undo
redo
select copper
collider capsule
select plinth
collider mesh
select ceramic
joint rope plinth 0 0.5 0
joint hinge
undo
unjoint
undo
select plinth
component Move x 1 y 0 channel 2
component Move y 0.5
component Spin
uncomponent Spin
impostor 1
sound Runtime/assets/hum.wav channel 0.5 12 1 2
detail 2
select ceramic
report
record 20
save
copy
paste
undo
screenshot proof
cutscene opening.sequence
'@ | Set-Content "$root/commands.txt" -Encoding ascii
$p=Start-Studio d3d11 developer 355 '--ui-test --developer-check'
Wait-Studio $p developer
$log="$root/Studio.log"
foreach($line in 'fog = 0.02','fog_height = 12','view = 2','time_scale = 0.5','Selected Copper','Added Box','Dropped 1 objects','14 objects','Added 1 joints','Removed 1 joints','Move on 1 objects','Removed 1 components','Impostors on for 1 objects','detail = 2','Copied 1 objects','15 objects','New cutscene opening.sequence','Saved cutscene','Recording finished'){Expect $log $line}
if(Select-String -Quiet '\[command\].*(Unknown|Usage|Not a number)' $log){throw 'A command failed'}
if(!(Select-String -Quiet '^LOOK 1 .* 0\.0(2|1999999\d*) 0 12 0' "$root/Studio.level")){throw 'The level does not store the fog'}
if(!(Select-String -Quiet '^JOINTS 1$' "$root/Studio.level") -or !(Select-String -Quiet '^4 4 1 0 0\.5 0 0 1 0 0 0 0 0 2 0\s*$' "$root/Studio.level")){throw 'The level does not store the joint'}
if(!(Select-String -Quiet '^COLLIDERS 2 \d+ 5 \d+ 3\s*$' "$root/Studio.level")){throw 'The level does not store the collision shapes'}
if(!(Select-String -Quiet '^COMPONENTS 1$' "$root/Studio.level") -or !(Select-String -Quiet '^\d+ Move 3 channel 2 x 1 y 0\.5\s*$' "$root/Studio.level")){throw 'The level does not store the component'}
if(!(Select-String -Quiet '^SOUNDS 1$' "$root/Studio.level") -or !(Select-String -Quiet '^\d+ "Runtime/assets/hum.wav" 2 1 2 0\.5 12\s*$' "$root/Studio.level")){throw 'The level does not store the sound'}
if(!(Select-String -Quiet '^IMPOSTORS 1 \d+\s*$' "$root/Studio.level")){throw 'The level does not store the impostor'}
if((Select-String '"Box' "$root/Studio.level").Count -ne 4){throw 'Repeat, undo and redo did not leave four boxes'}
if((Get-Content "$root/Studio.performance.csv").Count -ne 21){throw 'Expected 20 recorded frames'}
if((Get-Item "$root/Screenshots/proof.tga").Length -lt 1000000){throw 'No screenshot'}
$cut="$root/opening.sequence"
foreach($line in 'length 10','shot 0 eye','fade 0 0','mark 0 actor at'){Expect $cut $line}
if([double](Select-String '^say (\S+) 2 Speaker New line$' $cut).Matches[0].Groups[1].Value -lt 1){throw 'Dragging did not move the line'}
# The length of a cutscene can change while an entry is selected. "Used by" selects the object of its row, also when more have the same name.
$level=(Get-Content "$EngineRoot/Projects/Examples/Levels/Particles.level" -Raw) -replace '(?m)^"(Ground|Smoke)" ','"Twin" '
$runs=foreach($r in @{name='length';flags='';commands='cutscene long.sequence';clicks='+ Camera|slide:cut length|cut save'},
        @{name='users';flags='--project Projects/Examples/Examples.aqua-proj --open Levels/Particles.level';commands='select Anvil';clicks='right:asset:Puff.png|inspect asset|user 4|developer|open command line|command line|type:delete|Save'},
        # The 2D view of a 3D level: a click finds an object far behind the target, and one from above.
        @{name='front';flags='--project Projects/Examples/Examples.aqua-proj --open Levels/Playground.level';commands='select Hero';clicks='2D|scene:Zip end|developer|open command line|command line|type:delete|Save'},
        @{name='above';flags='--project Projects/Examples/Examples.aqua-proj --open Levels/Playground.level';commands='select Hero';clicks='2D|camera views|From above|scene:Friend|developer|open command line|command line|type:delete|Save'}){
    $r.cwd="$root/$($r.name)"
    New-Item "$($r.cwd)/Runtime","$($r.cwd)/Projects" -ItemType Directory | Out-Null
    New-Item "$($r.cwd)/.studio-test" -ItemType File | Out-Null
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$($r.cwd)/Runtime" -Recurse
    Copy-Item "$EngineRoot/Projects/Examples" "$($r.cwd)/Projects" -Recurse
    [IO.File]::WriteAllText("$($r.cwd)/Projects/Examples/Levels/Particles.level",$level)
    [IO.File]::WriteAllText("$($r.cwd)/commands.txt",$r.commands)
    $r.process=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $r.cwd -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --ui-test --screenshot aqua --screenshot-frame 110 $($r.flags) --run `"$($r.cwd)/commands.txt`" --clicks `"$($r.clicks)`""
    $null=$r.process.Handle
    $r
}
foreach($r in $runs){if(!$r.process.WaitForExit(30000) -or $r.process.ExitCode){throw "AQUA failed: $($r.name)"}}
$length=[double](Select-String '^length (\S+)$' "$root/length/long.sequence").Matches[0].Groups[1].Value
if($length -le 10.5){throw "The length did not change with an entry selected: $length"}
$left=Get-Content "$root/users/Projects/Examples/Levels/Particles.level" -Raw
if($left -notmatch '(?m)^"Twin" "@box"' -or $left -match '(?m)^"Twin" ""'){throw 'Used by selected another object with the same name'}
foreach($r in @{name='front';gone='Zip end'},@{name='above';gone='Friend'}){
    $names={param($file) Select-String '^"([^"]+)" "@' $file | ForEach-Object {$_.Matches[0].Groups[1].Value}}
    $lost=Compare-Object (& $names "$EngineRoot/Projects/Examples/Levels/Playground.level") (& $names "$root/$($r.name)/Projects/Examples/Levels/Playground.level")
    if("$($lost.InputObject)" -ne $r.gone){throw "2D view from $($r.name): the click took '$($lost.InputObject)', not '$($r.gone)'"}
}
# Frame, playing, walking, performance panel, cutscene moved, meters walked, height of the feet, LOD error.
$rows=Get-Content "$root/developer.log" | ForEach-Object {,($_ -split ' ')}
if($rows[0][7] -ne '2' -or [math]::Abs([double]$rows[1][7] - 1) -gt .15){throw 'The Performance slider did not change the LOD error from 2 to about 1 pixel'}
if(($rows | ForEach-Object {$_[0..4] -join ' '}) -join ',' -ne '190 0 0 0 1,239 1 1 1 1,305 1 1 1 1,320 0 0 1 1'){throw "Unexpected state: $(Get-Content "$root/developer.log")"}
if([double]$rows[2][5] -lt .3){throw 'Walking did not move'}
# It starts on top of the ball under the view target (2.8 m) and walks off onto the plinth or floor.
if([double]$rows[1][6] -lt 2.5 -or [double]$rows[2][6] -gt 2 -or [double]$rows[2][6] -lt -.1){throw 'The walker did not stand on the scene'}
# Flying moves the eye forward and keeps its distance to the target.
$fly=Get-Content "$root/fly.log" | ForEach-Object {,($_ -split ' ')}
if([double]$fly[1][0]-[double]$fly[0][0] -lt .5 -or [math]::Abs([double]$fly[1][1]-[double]$fly[0][1]) -gt .01){throw "The fly camera did not work: $(Get-Content "$root/fly.log")"}
# A bad command reports its reason and stops the file.
"fog banana`nfog 0.1" | Set-Content "$root/bad.txt" -Encoding ascii
"select plinth`ncomponent Switch channel 3`ncomponent Move seconds 0" | Set-Content "$root/limits.txt" -Encoding ascii
"select copper`ncollider mesh" | Set-Content "$root/exact.txt" -Encoding ascii
# Terrain: brushes with the mouse, then commands. One of two raised hills is undone.
@'
select terrain
body dynamic
'@ | Set-Content "$root/heavy.txt" -Encoding ascii
"terrain 64 100`nhills 3 20 40`nslopes`nlayer 1 Runtime/assets/grid.ppm 6`nmeet .5`nvary 1 1`nsculpt flatten 0 0 14 1 9`nsculpt paint 0 0 10 1 2`nplants copper 4 .5 1 5 300 .2`nplant 1 0 0 200 2`nunplant all 0 0 15`nsave`nplants terrain" | Set-Content "$root/land.txt" -Encoding ascii
Remove-Item "$root/Studio.level"
Wait-Studio (Start-Studio d3d11 brushes 380 '--ui-test --terrain-check') brushes
$lines=Get-Content "$root/Studio.level"
$from=[array]::IndexOf($lines,'TERRAIN 1')+2
$heights=$lines[$from..($from+128)] | ForEach-Object {$_ -split ' '} | ForEach-Object {[double]$_}
$raised=($heights | Where-Object {$_ -gt .01}).Count
if($heights.Count -ne 16641 -or $raised -lt 150 -or $raised -gt 750){throw "Expected one raised hill: $raised points"}
$painted=0
foreach($line in $lines[($from+129)..($from+257)]){$v=$line -split ' '; for($i=1;$i -lt $v.Count;$i+=3){if([int]$v[$i] -gt 100){$painted++}}}
if($painted -lt 50){throw "The brush painted $painted points"}
# One stroke planted, the next removed plants, and undo brought them back.
$from=[array]::IndexOf($lines,'PLANTS 1')
if($from -lt 0){throw 'The brush planted nothing'}
$planted=[int]($lines[$from+1] -split ' ')[2]
if($planted -lt 5 -or $planted -gt 60){throw "The brush planted $planted plants"}
Remove-Item "$root/Studio.level"
Wait-Studio (Start-Studio d3d11 land 60 '--run land.txt') land
foreach($line in 'Added terrain','Made hills','Painted by slope','Layer 1 uses','Terrain height 9.00','Plant 1 is copper','Planted ','Removed ','cannot be its own plant'){Expect $log $line}
if(!(Select-String -Quiet '^TRUNKS 1$' "$root/Studio.level") -or !(Select-String -Quiet '^\d+ 0 0\.2' "$root/Studio.level")){throw 'The level does not store the solid plants'}
if(!(Select-String -Quiet 'Runtime/assets/grid.ppm" 6 ' "$root/Studio.level")){throw 'The level does not store the layer texture'}
if(!(Select-String -Quiet '^BLENDS 1$' "$root/Studio.level")){throw 'The level does not store how the layers meet'}
if(!(Select-String -Quiet '^\d+ 1 0 0 0$' "$root/Studio.level")){throw 'The level does not store which layers hide their repeats'}
Wait-Studio (Start-Studio d3d11 heavy 60 '--run heavy.txt') heavy
Expect $log 'Terrain cannot be dynamic'
# Components in the Inspector: find, remove, a built script and a new script. Then the big view, and back.
Remove-Item "$root/Studio.level"
New-Item "$root/GameScripts" -ItemType Directory | Out-Null
Copy-Item "$EngineRoot/GameScripts/BobbingComponent.cpp" "$root/GameScripts"
(Get-Item "$root/GameScripts/BobbingComponent.cpp").LastWriteTime='2026-01-01' # Older than the build: no build notice.
New-Item "$root/Code.exe" -ItemType File | Out-Null # The chosen code editor. A test does not start it.
Set-Content "$root/Studio.editor" "$root/Code.exe" -Encoding ascii
$a=Start-Studio d3d11 components 200 '--ui-test --component-check'
if(!$a.WaitForExit(40000) -or $a.ExitCode -ne 0){throw 'Studio failed: components'}
if(!(Select-String -Quiet '^\d+ BobbingComponent 0\s*$' "$root/Studio.level") -or !(Select-String -Quiet '^\d+ Bounce 0\s*$' "$root/Studio.level")){throw 'The level does not store the scripts'}
if(!(Select-String -Quiet 'Opened with Code: ".+" --goto ".+Bounce\.cpp"' "$root/Studio.log")){throw 'The new script did not open in the chosen editor'}
if(Select-String -Quiet '^\d+ Spin ' "$root/Studio.level"){throw 'Remove did not remove the component'}
if(!(Select-String -Quiet -SimpleMatch 'Script script({"Bounce",' "$root/GameScripts/Bounce.cpp")){throw 'No script file'}
if(!(Select-String -Quiet '\[scripts\] Made .*Bounce.cpp' $log)){throw 'The log has no new script'}
Wait-Studio (Start-Studio d3d11 big 150 '--ui-test --component-check --stop-big') big
$views=@{shaded='0';normals='2';clay='6';wireframe='9'}
foreach($name in $views.Keys){"view $($views[$name])`ngrid 1`ncolliders 1`nlights 1" | Set-Content "$root/$name.txt" -Encoding ascii}
foreach($set in @(@('d3d11','shaded'),@('d3d11','normals'),@('d3d11','wireframe')),@(@('vk','shaded'),@('vk','normals'),@('vk','wireframe')),@(@('gl','shaded'),@('gl','normals'),@('gl','wireframe'))){
    $running=foreach($s in $set){,@((Start-Studio $s[0] "$($s[0])-$($s[1])" 90 "--run $($s[1]).txt"),"$($s[0])-$($s[1])")}
    foreach($r in $running){Wait-Studio $r[0] $r[1]}
    $hash=foreach($r in $running){(Get-FileHash "$root/$($r[1]).tga").Hash}
    if(($hash | Sort-Object -Unique).Count -ne 3){throw "Render views look the same: $($set[0][0])"}
}
Wait-Studio (Start-Studio d3d11 bad 60 '--run bad.txt') bad
Expect $log 'Not a number: banana'
if(Select-String -Quiet -SimpleMatch 'fog = 0.1' $log){throw 'The file went on after an error'}
Wait-Studio (Start-Studio d3d11 limits 60 '--run limits.txt') limits
Expect $log 'seconds is from 0.1 to 600'
"select copper`nsound Runtime/assets/crystal.obj" | Set-Content "$root/noise.txt" -Encoding ascii
Wait-Studio (Start-Studio d3d11 noise 60 '--run noise.txt') noise
Expect $log 'not a sound'
Wait-Studio (Start-Studio d3d11 exact 60 '--run exact.txt') exact
Expect $log 'An exact mesh needs a static body'
'Developer menu, command line, settings, sound, undo, drop, repeat, report, recording, screenshot, copy, paste, cutscene editing, playback, fly camera, walk mode, terrain, scripts, big view and render views passed'
