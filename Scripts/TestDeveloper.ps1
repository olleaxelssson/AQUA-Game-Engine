# Studio's developer tools and cutscene editor, driven through the UI, then render views on each graphics API.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root
$log="$root/Studio.log"
$level="$root/Studio.level"
Invoke-Aqua forest "--ui-test --forest-check --open Runtime/assets/Forest.level --run `"$PSScriptRoot/Forest.txt`"" -Frame 75
$texture=Get-Content "$root/texture.log"
if($texture[0] -ne '0' -or !(Test-Near $texture[1] 100 8) -or $texture[2] -ne '0'){throw "Full texture distance slider or reset failed. Got $texture"}
$grass=Get-Content "$root/grass.log"
$values=$grass[1] -split ' '
if($grass[0] -ne '100 1 1' -or $grass[2] -ne '100 1 1' -or !(Test-Near $values[0] 50 2) -or !(Test-Near $values[1] 1.625 .05) -or !(Test-Near $values[2] 1.625 .05)){throw "Grass sliders or reset failed. Got $grass"}
$counts=Get-Content "$root/forest.log"
if($counts[0] -ne '390 1 0' -or $counts[1] -notmatch '^(\d+) 1 0$' -or !(Test-Near $Matches[1] 5000 100)){throw "Expected a live tree count change without level edits. Got $counts"}
Invoke-Aqua developer '--ui-test --developer-check' -Frame 355 -Commands @'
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
impostor above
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
'@
Assert-File $log 'fog = 0\.02','fog_height = 12','view = 2','time_scale = 0\.5','Selected Copper','Added Box','Dropped 1 objects','14 objects','Added 1 joints','Removed 1 joints','Move on 1 objects','Removed 1 components','Impostors from above on for 1 objects','detail = 2','Copied 1 objects','15 objects','New cutscene opening\.sequence','Saved cutscene','Recording finished' '\[command\].*(Unknown|Usage|Not a number)'
Assert-File $level '^LOOK 1 .* 0\.0(2|1999999\d*) 0 12 0','^JOINTS 1$','^4 4 1 0 0\.5 0 0 1 0 0 0 0 0 2 0\s*$','^COLLIDERS 2 \d+ 5 \d+ 3\s*$','^COMPONENTS 1$','^\d+ Move 3 channel 2 x 1 y 0\.5\s*$',
    '^SOUNDS 1$','^\d+ "Runtime/assets/hum\.wav" 2 1 2 0\.5 12\s*$','^IMPOSTORS 1 \d+\s*$','^ABOVE 1 \d+\s*$'
if((Select-String '"Box' $level).Count -ne 4){throw 'Repeat, undo and redo did not leave four boxes'}
if((Get-Content "$root/Studio.performance.csv").Count -ne 21){throw 'Expected 20 recorded frames'}
if(Import-Csv "$root/Studio.performance.csv" | Where-Object {!($_.wait_render_ms -match '^[\d.e-]+$' -and $_.wait_submit_ms -match '^[\d.e-]+$')}){throw 'The recording has no waits'}
if((Get-Item "$root/Screenshots/proof.tga").Length -lt 1000000){throw 'No screenshot'}
$cut="$root/opening.sequence"
Assert-File $cut 'length 10','shot 0 eye','fade 0 0','mark 0 actor at'
if([double](Select-String '^say (\S+) 2 Speaker New line$' $cut).Matches[0].Groups[1].Value -lt 1){throw 'Dragging did not move the line'}
# Frame, playing, walking, performance panel, cutscene moved, meters walked, height of the feet, LOD error.
$rows=Read-Rows "$root/developer.log"
if($rows[0][7] -ne '2' -or !(Test-Near $rows[1][7] 1 .15)){throw 'The Performance slider did not change the LOD error from 2 to about 1 pixel'}
if(($rows | ForEach-Object {$_[0..4] -join ' '}) -join ',' -ne '190 0 0 0 1,239 1 1 1 1,305 1 1 1 1,320 0 0 1 1'){throw "Unexpected state: $rows"}
if([double]$rows[2][5] -lt .3){throw 'Walking did not move'}
# It starts on top of the ball under the view target (2.8 m) and walks off onto the plinth or floor.
if([double]$rows[1][6] -lt 2.5 -or [double]$rows[2][6] -gt 2 -or [double]$rows[2][6] -lt -.1){throw 'The walker did not stand on the scene'}
# Flying moves the eye forward and keeps its distance to the target.
$fly=Read-Rows "$root/fly.log"
if([double]$fly[1][0]-[double]$fly[0][0] -lt .5 -or !(Test-Near $fly[1][1] $fly[0][1] .01)){throw "The fly camera did not work: $fly"}
# The length of a cutscene can change while an entry is selected. "Used by" selects the object of its row, also when more have the same name.
$examples="$EngineRoot/Projects/Examples"
Copy-Item $examples "$root/Twins" -Recurse
$particles="$root/Twins/Levels/Particles.level"
[IO.File]::WriteAllText($particles,((Read-Text $particles) -replace '(?m)^"(Ground|Smoke)" ','"Twin" '))
$delete='developer|open command line|command line|type:delete|Save'
Wait-Runs @((Start-Aqua length -Folder "$root/length" -Commands 'cutscene long.sequence' -Clicks '+ Camera|slide:cut length|cut save'),
    (Start-Aqua users -Game "$root/Twins" -Level Particles -Commands 'select Anvil' -Clicks "right:asset:Puff.png|inspect asset|user 4|$delete"),
    # The 2D view of a 3D level: a click finds an object far behind the target, and one from above.
    (Start-Aqua front -Game $examples -Level Playground -Commands 'select Hero' -Clicks "2D|scene:Zip end|$delete"),
    (Start-Aqua above -Game $examples -Level Playground -Commands 'select Hero' -Clicks "2D|camera views|From above|scene:Friend|$delete")) -Seconds 30
$length=[double](Select-String '^length (\S+)$' "$root/length/long.sequence").Matches[0].Groups[1].Value
if($length -le 10.5){throw "The length did not change with an entry selected: $length"}
Assert-File "$root/users/Game/Levels/Particles.level" '^"Twin" "@box"' '^"Twin" ""'
foreach($r in @('front','Zip end'),@('above','Friend')){
    $all,$left=foreach($game in $examples,"$root/$($r[0])/Game"){,@(Select-String '^"([^"]+)" "@' "$game/Levels/Playground.level" | ForEach-Object {$_.Matches[0].Groups[1].Value})}
    $lost="$((Compare-Object $all $left).InputObject)"
    if($lost -ne $r[1]){throw "2D view from $($r[0]): the click took '$lost', not '$($r[1])'"}
}
# Terrain: brushes with the mouse, then commands. One of two raised hills is undone.
Remove-Item $level
Invoke-Aqua brushes '--ui-test --terrain-check' -Frame 380
$lines=Get-Content $level
$from=[array]::IndexOf($lines,'TERRAIN 1')+2
$heights=$lines[$from..($from+128)] | ForEach-Object {$_ -split ' '} | ForEach-Object {[double]$_}
$raised=($heights | Where-Object {$_ -gt .01}).Count
if($heights.Count -ne 16641 -or $raised -lt 150 -or $raised -gt 750){throw "Expected one raised hill: $raised points"}
$painted=0
foreach($line in $lines[($from+129)..($from+257)]){$v=$line -split ' ';for($i=1;$i -lt $v.Count;$i+=3){if([int]$v[$i] -gt 100){$painted++}}}
if($painted -lt 50){throw "The brush painted $painted points"}
# One stroke planted, the next removed plants, and undo brought them back.
$from=[array]::IndexOf($lines,'PLANTS 1')
if($from -lt 0){throw 'The brush planted nothing'}
$planted=[int]($lines[$from+1] -split ' ')[2]
if($planted -lt 5 -or $planted -gt 60){throw "The brush planted $planted plants"}
Remove-Item $level
# A map of Tiled comes first: a layer of tiles with a body, and a trigger.
@'
<map version="1.10" orientation="orthogonal" width="2" height="1" tilewidth="16" tileheight="16"><tileset firstgid="1" name="Ground" tilewidth="16" tileheight="16"><image source="Runtime/assets/grid.ppm" width="32" height="16"/></tileset>
<layer name="Rock" width="2" height="1"><properties><property name="solid" type="bool" value="true"/></properties><data encoding="csv">1,2</data></layer><objectgroup><object name="Door" x="0" y="0" width="16" height="16"/></objectgroup></map>
'@ | Set-Content "$root/two.tmx" -Encoding ascii
Invoke-Aqua land -Commands 'spawn two.tmx','terrain 64 100','mountains 3 40 60','hills 3 20 40','slump 50 20','slopes','layer 1 Runtime/assets/grid.ppm 6','meet .5','vary 1 1','sculpt flatten 0 0 14 1 9','sculpt paint 0 0 10 1 2','plants copper 4 .5 1 5 300 .2','plant 1 0 0 200 2','unplant all 0 0 15','warmth .25','magenta -.5','fog_start 12','rows 240','screen .5','save','plants terrain'
Assert-File $log 'Added Rock','Added terrain','Made mountains','Made hills','The soil slid','Painted by slope','Layer 1 uses','Terrain height 9\.00','Plant 1 is copper','Planted ','Removed ','cannot be its own plant'
# Solid plants, the texture of a layer, how the layers meet, and which of them hide their repeats.
Assert-File $level '^TRUNKS 1$','^\d+ 0 0\.2','Runtime/assets/grid\.ppm" 6 ','^BLENDS 1$','^\d+ 1 0 0 0$','^WHITE 0\.25 -0\.5$','^FOGSTART 12$','^SCREEN 0\.5 240$'
Invoke-Aqua heavy -Commands 'select terrain','body dynamic'
Assert-File $log 'Terrain cannot be dynamic'
# Components in the Inspector: find, remove, a built script and a new script. Then the big view, and back.
Remove-Item $level
New-Item "$root/GameScripts" -ItemType Directory | Out-Null
Copy-Item "$EngineRoot/GameScripts/BobbingComponent.cpp" "$root/GameScripts"
(Get-Item "$root/GameScripts/BobbingComponent.cpp").LastWriteTime='2026-01-01' # Older than the build: no build notice.
New-Item "$root/Code.exe" -ItemType File | Out-Null # The chosen code editor. A test does not start it.
Set-Content "$root/Studio.editor" "$root/Code.exe" -Encoding ascii
Invoke-Aqua components '--ui-test --component-check' -Frame 200
Assert-File $level '^\d+ BobbingComponent 0\s*$','^\d+ Bounce 0\s*$' '^\d+ Spin '
Assert-File $log 'Opened with Code: ".+" --goto ".+Bounce\.cpp"','\[scripts\] Made .*Bounce\.cpp'
Assert-File "$root/GameScripts/Bounce.cpp" 'Script script\(scriptOf<Code>\("Bounce",'
Invoke-Aqua big '--ui-test --component-check --stop-big' -Frame 150
foreach($api in $apis){
    $views=foreach($view in 0,2,9){Start-Aqua "$api-$view" -Frame 90 -Api $api -Commands "view $view",'grid 1','colliders 1','lights 1'} # Shaded, normals and wireframe.
    Wait-Runs $views
    if(($views | ForEach-Object {(Get-FileHash $_.picture).Hash} | Sort-Object -Unique).Count -ne 3){throw "Render views look the same: $api"}
}
# A bad command reports its reason and stops the file.
Invoke-Aqua bad -Commands 'fog banana','fog 0.1'
Assert-File $log 'Not a number: banana' 'fog = 0\.1'
foreach($r in @(@('select plinth','component Switch channel 3','component Move seconds 0'),'seconds is from 0\.1 to 600'),
        @(@('select copper','sound Runtime/assets/crystal.obj'),'not a sound'),@(@('select copper','collider mesh'),'An exact mesh needs a static body')){
    Invoke-Aqua refused -Commands $r[0]
    Assert-File $log $r[1]
}
'Developer menu, command line, settings, sound, undo, drop, repeat, report, recording, screenshot, copy, paste, cutscene editing, playback, fly camera, walk mode, terrain, scripts, big view and render views passed'
