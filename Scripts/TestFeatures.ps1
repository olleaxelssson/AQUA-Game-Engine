# Runs the levels of Projects/Examples. For each one: AQUA edits it, undoes, redoes, saves and exports it, then plays a
# fixed number of steps. The exported game must have its objects in the same places after the same steps, on each graphics API.
param([string[]]$Only)
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
. "$PSScriptRoot/Picture.ps1"
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
$player=if($env:AQUA_PLAYER){$env:AQUA_PLAYER}else{"$EngineRoot/build/cmake/bgfx/Player.exe"}
$studio=if($env:AQUA_EXE){$env:AQUA_EXE}else{"$EngineRoot/AQUA.exe"}
# clicks: what the mouse does in the Inspector for the object `click`, after which the saved level needs clicked.
# edit: commands that change the level. has: what the saved level needs after undo and redo. frame: 1/60 s each. moves: what the poses must show.
$features=@(
    @{name='Detail';frame=2;edit='select "Small stone 1"','lod 0.5 nothing';has='(?m)^2 0\.1\d* 5$','(?m)^2 0.00499999989 0 ""$'
      click='Small stone 2';clicks='transform|material|show detail 3|slide:detail below 1|Undo|slide:detail below 1|Save'
      clicked='(?m)^4 0\.1\d* 4\n0 0\.5\d+ 1 ""$'
      moves={param($p) $p.Count -eq 20}}
    @{name='Particles';frame=90;edit='select Sparks','component Particles rate 60';has='(?m)^6 Particles .*rate 60 '
      click='Fountain';clicks='transform|slide:value burst|Undo|slide:value radius|Save'
      clicked='(?m)^8 Particles (?!.*burst).* radius 0?\.?[1-9]'
      moves={param($p) $p.Count -eq 9}}
    @{name='Navigation';frame=700;edit='select Courier','component Agent text Flag speed 2.5','walkable 1';has='(?m) Agent .*speed 2\.5 ','(?m)^\d+ 0 "Flag"$'
      click='Walkable floor';clicks='transform|material|show walkable|slide:value width|Undo|slide:value radius|Save'
      clicked='(?m) Navigation .*depth 24 height 8 radius .* width 24$'
      moves={param($p) [Math]::Abs($p['Courier'][0]-1.5) -lt 1 -and [Math]::Abs($p['Courier'][2]-9) -lt 1 -and [Math]::Abs($p['Climber'][1]-1.5) -lt .05 -and [Math]::Abs($p['Climber'][0]+1) -lt 1}}
    @{name='Keys';frame=60;edit='select Lever','component Press near 2.5';has='(?m)^5 Press .*near 2\.5','(?m)^\d+ 0 "Open or close the door"$'
      click='Target';clicks='transform|material|slide:value near|Undo|slide:value channel|Save'
      clicked='(?m)^6 Press (?!.*near [1-9]).*channel (?!2\b)'
      moves={param($p) $p['Door'][1] -eq 1.5 -and $p['Target'][1] -eq 1.5}}
    @{name='Movement';frame=60;edit='select Hero','component CharacterMovementComponent speed 4';has='(?m) CharacterMovementComponent .*speed 4$','(?m)^\d+ 0 "Post"$'
      click='Jump pad';clicks='transform|material|slide:value height|Undo|slide:value height|Save'
      clicked='(?m) JumpPadComponent 1 height (?!3$)'
      moves={param($p) [Math]::Abs($p['Hero'][1]-1) -lt .05 -and $p['Guard'][0] -gt -7}}
    @{name='Actions';frame=60;edit='select Turret','component WeaponComponent every 2';has='(?m) WeaponComponent .*every 2 ','(?m)^\d+ 0 "Shell"$'
      click='Belt';clicks='transform|material|slide:value x|Undo|slide:value z|Save'
      clicked='(?m) ConveyorBeltComponent \d .*z (?!3$)'
      moves={param($p) [Math]::Abs($p['Hero'][1]-1) -lt .05 -and [Math]::Abs($p['Crate'][1]-.4) -lt .05}}
    @{name='Adventure';frame=60;edit='select Alarm','component TintComponent glow 4';has='(?m) TintComponent .*glow 4 ','(?m)^\d+ 0 "coins 10 = spare 24"$'
      click='Craft';clicks='transform|material|slide:value force|Undo|slide:value height|Save'
      clicked='(?m) HoverComponent \d .*height (?!1\.2)'
      moves={param($p) [Math]::Abs($p['Hero'][1]-1) -lt .05 -and [Math]::Abs($p['Craft'][1]-1.2) -lt .15}}
    @{name='Playground';frame=60;edit='select Lift','component Move seconds 5';has='(?m) Move .*seconds 5 ','(?m)^\d+ 0 "Drive the car"$'
      click='Car';clicks='transform|material|slide:value power|Undo|slide:value speed|Save'
      clicked='(?m) WheeledVehicleComponent \d .*speed (?!25)'
      moves={param($p) [Math]::Abs($p['Hero'][1]-1) -lt .05 -and [Math]::Abs($p['Car'][1]-.55) -lt .12 -and [Math]::Abs($p['Ship'][1]-1) -lt .1 -and $p['Boat'][1] -gt 1}}
    @{name='Copies';frame=130;edit='select Builder','component GridPlacementComponent reach 9';has='(?m)^LEVEL\d+ 10 ','(?m) GridPlacementComponent .*reach 9'
      click='Forest';clicks='transform|material|slide:value gap|Undo|slide:value slope|Save'
      clicked='(?m) FoliageScatterComponent \d .*slope (?!35)'
      moves={param($p) [Math]::Abs($p['Tree'][1]-.75) -lt .05 -and $p['Ball'][1] -gt .2}} # The last ones with these names are copies.
    @{name='Crowd';frame=1200;edit='select Blue','component Agent speed 3';has='(?m)^7 Agent .*speed 3 ','(?m)^\d+ 0 "Red home"$'
      click='Red door';clicks='transform|material|slide:value wide|Undo|slide:value deep|Save'
      clicked='(?m)^10 SpawnerComponent \d .*deep (?!9)'
      moves={param($p) $p['Blue'][0] -gt 6 -and $p['Red'][0] -lt -6}}
    @{name='Minds';frame=300;edit='select Deer','component Senses sees 18';has='(?m)^\d+ Senses .*sees 18','(?m)^\d+ 2 "../Brains/Animal.brain"$'
      click='Mud';clicks='transform|material|slide:value cost|Undo|slide:value cost|Save'
      clicked='(?m)^\d+ Zone \d .*cost (?!8 )'
      moves={param($p) [Math]::Abs($p['Deer'][2]-$p['Wolf 3'][2]) -lt 6 -and $p['Deer'][2] -lt -10 -and $p['Mia'][0] -lt -12.5 -and $p['Red 1'][0] -lt 8}}
    @{name='Rules';frame=300;edit='select "Car 2"','component Driver speed 8';has='(?m)^\d+ Driver .*speed 8','(?m)^\d+ 0 "../Brains/Three coins.brain"$'
      click='Rooms';clicks='transform|material|slide:value seed|Undo|slide:value rooms|Save'
      clicked='(?m)^\d+ Rooms \d .*rooms (?!6 )'
      moves={param($p) $r=[Math]::Sqrt($p['Car 3'][0]*$p['Car 3'][0]+$p['Car 3'][2]*$p['Car 3'][2]);$r -gt 31 -and $r -lt 37 -and [Math]::Abs($p['Car 1'][2]) -gt 12 -and $p['Gate'][1] -eq 1.25}}
    @{name='Together';frame=60;edit='select "Second player"','component SecondPlayer reach 3';has='(?m) SecondPlayer .*reach 3'
      click='Ball';clicks='transform|material|Save'
      clicked='(?m)^"Ball" '
      moves={param($p) [Math]::Abs($p['Second player'][1]-.9) -lt .1}}
    @{name='Prefabs';frame=130;edit='select Foot','component Spin y 2';has='(?m)^PREFABS 3$','(?m)^3 2048 "Foot"$','(?m)^7 32 "Bulb"$','(?m)^-1 0 "Foot"$'
      click='Blue lamp';clicks='object menu|reset prefab|Undo|object menu|reset prefab|Save'
      clicked='(?ms)^PREFABS 1\r?$.*^-1 0 "Foot"\r?$'
      moves={param($p) $p['Sign'][0] -gt 4.5 -and $p['Blue lamp'][0] -eq 0}}
    @{name='Settings';frame=60;edit='select Title','component Text text "Game settings" size 40';has='(?m)^TEXTS \d+$','(?m)^\d+ 0 "Game settings"$'
      click='Door switch';clicks='transform|material|slide:value x|Undo|slide:value y|text Toggle|type: now|slide:screen Title|Save|Play|key:Tab|screen Door switch'
      clicked='(?m)^11 Text .*x [1-9]\d* y 20\r?$','(?m) Toggle .* x 32 y (?!264$)','(?m)^\d+ 0 "Open.* now.*"$'
      moves={param($p) [Math]::Abs($p['Door'][1]-1.5) -lt .01}}
    @{name='Joints';frame=150;edit='select Cart','axis move z -1 1 position 0.5 200'
      has='(?m)^AXES 4$','(?m)^7 0  1 0 3 2 1 500 2 1  0 0 0 0 0 1000 2 1  1 -1 1 1 0.5 200 2 1 '
      click='Carousel';clicks='transform|material|body|joints|slide:target Turn y|Undo|slide:target Turn y|Save'
      clicked='(?m)^AXES 4\n3 0 (?!.* 0\.872\d* 5000).* 5000 '
      moves={param($p) [Math]::Abs($p['Carousel'][0]+6) -lt .05 -and $p['Cart'][0] -gt 5 -and $p['Cart'][2] -gt 3.3 -and $p['Platform'][1] -lt 1.55 -and $p['Arm'][1] -lt 2.6}}
    @{name='Ragdoll';frame=200;edit='select Faller','component Ragdoll bend 40';has='(?m) Ragdoll .*bend 40 '
      click='Target';clicks='transform|material|slide:value bend|Undo|slide:value mass|Save'
      clicked='(?m) Ragdoll 2 channel 1 mass '
      moves={param($p) $p['Ball'][2] -lt 4.5}}
    @{name='Materials';frame=120;edit='select "Wood box"','physics 0 0.05 Assets/Materials/Ice.physics'
      click='Wood box';clicks='transform|material|body|slide:friction|Undo|detach physics|slide:friction|Save'
      clicked='(?m)^PHYSICS 8$'
      has='(?m)^PHYSICS 9$','(?m)^6 "../Assets/Materials/Ice.physics"$'
      moves={param($p) $p['Ice box'][2] -lt 5 -and $p['Wood box'][2] -lt 5 -and $p['Rubber box'][2] -gt 7 -and $p['Rubber ball'][1] -gt $p['Ice ball'][1]+.3}}
    @{name='Platformer';frame=200;edit='select Player','component Player2D jump 4';has='(?m) Player2D .*jump 4 ','(?m)^PLANE 1$'
      click='Ground';clicks='tools|tiles|tile Slope up|tile Slope down|tiles Box|slide:view|tiles Erase|slide:view|Undo|Save'
      clicked='(?m)^PLANE 1$','(?m)^\d+ 0 "-1 -4 .*010101','(?m) Tiles \d columns 8 falls 0 rises -1 '
      moves={param($p) [Math]::Abs($p['Player'][0]-3) -lt .1 -and [Math]::Abs($p['Player'][1]-.5) -lt .1 -and $p['Lift'][0] -gt 33 -and [Math]::Abs($p['Crate 2'][1]-1.5) -lt .05}}
    @{name='Above';frame=200;edit='select "Crate 1"','component Sprite layer 2';has='(?m) Sprite .*layer 2','(?m)^PLANE 2$'
      click='Player';clicks='transform|material|slide:value speed|Undo|slide:value jump|Save'
      clicked='(?m) Player2D .*jump .*speed 5 '
      moves={param($p) [Math]::Abs($p['Player'][1]) -lt .1 -and [Math]::Abs($p['Crate 1'][1]+3) -lt .01 -and $p['Slime'][1] -lt 4}}
    @{name='Story';frame=60;edit='select Story','component Story once 0';has='(?m) Story 1 once 0$','(?m)^11 0 "../Stories/Gate.story"$'
      click='Story';clicks='tools|story|story show all|story step 5|story New place on the map|view|story show all|story step 7|story + Say|story Words|type:Hello|story + Wait|story undo|Save'
      clicked='(?m)^"Place 1" "" "" -0\.8'
      moves={param($p) [Math]::Abs($p['Gate'][1]-1.5) -lt .01}} # Nobody answers.
    @{name='Faces';frame=100;edit='select Smiler','component Shape value 0.8';has='(?m) Shape .*value 0\.8','(?m)^\d+ \d+ "smile"$'
      click='Smiler';clicks='transform|material|slide:value value|Undo|text Shape|shape open|slide:value fade|Save'
      clicked='(?m) Shape 3 channel 1 fade (?!0\.2 )','(?m)^\d+ \d+ "open"$'
      moves={param($p) $p.Count -ge 10}} # The faces are compared in the pictures.
    @{name='Wave';frame=120;edit='select Guard','component Clip fade 0.4';has='(?m)^5 Clip .*fade 0\.4','(?m)^5 2 "r_arm"$','(?m)^2 3 "r_arm"$'
      click='Hero';clicks='transform|material|slide:value fade|Undo|text Clip|bone r_fore|slide:value speed|Save'
      clicked='(?m)^2 Clip 3 channel 2 clip 2 speed ','(?m)^2 3 "r_fore"$'
      moves={param($p) $p['Guard'][2] -gt 1 -and $p['Guard'][2] -lt 5}} # The arms are compared in the pictures.
    @{name='States';frame=200;edit='select Guard','component StateGraph face 0';has='(?m) StateGraph 1 face 0$','(?m)^2 1 "../Animations/Hero.states"$','(?m)^5 1 "../Animations/Guard.states"$'
      click='Hero';clicks='tools|state graph|state way 3|state end|state + State|state undo|state 4|state name|type:!|slide:state Speed|state 2|state + mix|slide:state For|transform|slide:value distance|Save'
      clicked='(?m) Avatar 1 distance (?!3\.5)'
      moves={param($p) $p['Guard'][2] -gt 3 -and $p['Guard'][2] -lt 7 -and [Math]::Abs($p['Guard'][0]-3) -lt .01}}
)
if($Only){$features=@($features | Where-Object {$_.name -in $Only})}
function Wait-All($runs){
    $limit=(Get-Date).AddSeconds(60)
    foreach($r in $runs){
        if(!$r.process.WaitForExit([Math]::Max(1,($limit-(Get-Date)).TotalMilliseconds))){
            $runs | ForEach-Object {if(!$_.process.HasExited){$_.process.Kill()}}
            throw "$($r.name) did not finish"
        }
    }
    foreach($r in $runs){if($r.process.ExitCode){throw "$($r.name) failed: $(Get-Content "$($r.cwd)/player-error.txt" -ErrorAction SilentlyContinue)"}}
}
function Read-Poses($file){
    $all=@{}
    foreach($line in Get-Content $file){if($line -match '^"(.*)" (.*)$'){$all[$Matches[1]]=[double[]]($Matches[2] -split ' ')}}
    $all
}
if(!$features){throw "No example level is named $Only"}
$edits=foreach($f in $features){
    $cwd="$root/$($f.name)"
    New-Item "$cwd/Runtime","$cwd/build/cmake/bgfx","$cwd/ThirdParty","$cwd/Projects" -ItemType Directory | Out-Null
    Copy-Item "$EngineRoot/Projects/Examples" "$cwd/Projects/Examples" -Recurse
    [IO.File]::WriteAllText("$cwd/Projects/Examples/Examples.aqua-proj","PROJECT1`n`"Examples`"`n`"Levels/$($f.name).level`"`n") # The game begins there.
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$cwd/Runtime" -Recurse
    Copy-Item $player "$cwd/build/cmake/bgfx/Player.exe"
    Copy-Item "$EngineRoot/build/cmake/bgfx/redist" "$cwd/build/cmake/bgfx" -Recurse
    foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
        $to=$cwd+$license.FullName.Substring($EngineRoot.Length)
        New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
        Copy-Item $license.FullName $to
    }
    Set-Content "$cwd/commands.txt" (@($f.edit)+'undo','redo','save',"export ../../out $($f.name)",'play',"step $(2*$f.frame)",'poses ../../poses.txt') -Encoding ascii
    $p=Start-Process $studio -WorkingDirectory $cwd -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project Projects/Examples/Examples.aqua-proj --open Levels/$($f.name).level --screenshot aqua --screenshot-frame 60 --run ../../commands.txt"
    $null=$p.Handle
    @{name="AQUA $($f.name)";cwd=$cwd;process=$p}
    $cwd="$root/$($f.name)-clicks"
    New-Item "$cwd/Runtime","$cwd/Projects" -ItemType Directory | Out-Null
    New-Item "$cwd/.studio-test" -ItemType File | Out-Null
    Copy-Item "$EngineRoot/Projects/Examples" "$cwd/Projects/Examples" -Recurse
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$cwd/Runtime" -Recurse
    Set-Content "$cwd/commands.txt" "select `"$($f.click)`"" -Encoding ascii
    $p=Start-Process $studio -WorkingDirectory $cwd -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --ui-test --project Projects/Examples/Examples.aqua-proj --open Levels/$($f.name).level --screenshot aqua --screenshot-frame $(20+10*$f.clicks.Split('|').Count) --run ../../commands.txt --clicks `"$($f.clicks)`""
    $null=$p.Handle
    @{name="Clicks $($f.name)";cwd=$cwd;process=$p}
}
Wait-All $edits
foreach($f in $features){
    $log=Get-Content "$root/$($f.name)/Studio.log" -Raw
    if($log -match ' error +\[.*'){throw "$($f.name): $($Matches[0])"}
    $level=Get-Content "$root/$($f.name)/Projects/Examples/Levels/$($f.name).level" -Raw
    $byHand=Get-Content "$root/$($f.name)-clicks/Projects/Examples/Levels/$($f.name).level" -Raw
    foreach($part in $f.clicked){if($byHand -replace "`r" -notmatch $part){throw "$($f.name): the level saved with the mouse has no $part"}}
    foreach($part in $f.has){if($level -replace "`r" -notmatch $part){throw "$($f.name): the saved level has no $part"}}
}
$games=foreach($f in $features){foreach($api in 'd3d11','vk','gl'){@{feature=$f;api=$api;name="$($f.name) $api";cwd="$root/$($f.name)/$api"}}}
for($i=0;$i -lt $games.Count;$i+=6){ # Six at a time.
    $some=$games[$i..([Math]::Min($i+5,$games.Count-1))]
    foreach($g in $some){
        New-Item $g.cwd -ItemType Directory | Out-Null
        $g.process=Start-Process "$root/$($g.feature.name)/out/$($g.feature.name).exe" "--$($g.api) --poses $($g.feature.frame) --screenshot picture --screenshot-frame $($g.feature.frame+20)" -WorkingDirectory $g.cwd -WindowStyle Hidden -PassThru
        $null=$g.process.Handle
    }
    Wait-All $some
}
foreach($f in $features){
    $want=Read-Poses "$root/$($f.name)/poses.txt"
    if(!(& $f.moves $want)){throw "$($f.name): wrong places: $($want.GetEnumerator() | ForEach-Object {"$($_.Key) $($_.Value[0..2])"})"}
    $mine=@($games | Where-Object {$_.feature -eq $f})
    $far=0
    foreach($g in $mine){
        $have=Read-Poses "$($g.cwd)/poses.txt"
        foreach($name in $want.Keys | Where-Object {$_ -notmatch '^Player start'}){
            foreach($k in 0..2){$far=[Math]::Max($far,[Math]::Abs($want[$name][$k]-$have[$name][$k]))}
        }
        if($far -gt .01){throw "$($g.name) does not agree with AQUA: $far m"}
    }
    $views=foreach($g in $mine){,[Picture]::Middle("$($g.cwd)/picture.tga",0,0,0,0)}
    $others=[Picture]::Differ($views[0],$views[1]),[Picture]::Differ($views[0],$views[2])
    if(($others | Measure-Object -Maximum).Maximum -gt 1){throw "$($f.name): the pictures do not agree: $others"}
    '{0}: AQUA and the game agree to {1:n4} m. Picture differences, 0 to 255: Vulkan {2:n2}, OpenGL {3:n2}' -f $f.name,$far,$others[0],$others[1]
}
if($features.name -contains 'Keys'){ # E at the lever opens the door until the next press. A click only moves the target while it is down.
    $runs=@(@{api='d3d11';press='E|0.5,0.5';door=4.5;at=160},@{api='vk';press='E|Up|E';door=1.5;at=160},@{api='gl';press='0.5,0.5';door=1.5;at=38;up=$true})
    foreach($r in $runs){
        $r.cwd="$root/Keys/press-$($r.api)";$r.name="Keys $($r.press)"
        New-Item $r.cwd -ItemType Directory | Out-Null
        $r.process=Start-Process "$root/Keys/out/Keys.exe" "--$($r.api) --press `"$($r.press)`" --poses $($r.at) --screenshot picture --screenshot-frame 170" -WorkingDirectory $r.cwd -WindowStyle Hidden -PassThru
        $null=$r.process.Handle
    }
    Wait-All $runs
    foreach($r in $runs){
        $p=Read-Poses "$($r.cwd)/poses.txt"
        if([Math]::Abs($p['Door'][1]-$r.door) -gt .01 -or ($p['Target'][1] -gt 1.51) -ne [bool]$r.up){throw "$($r.name): the door is at $($p['Door'][1]), the target at $($p['Target'][1])"}
        $felt=@(Get-Content "$($r.cwd)/rumble.log" -ErrorAction SilentlyContinue).Count # Only the lever has a Rumble, for 0.6 s after each E that opens the door.
        if(($r.press -like 'E*') -ne ($felt -gt 25 -and $felt -lt 45)){throw "$($r.name): vibration in $felt frames"}
        "$($r.name) passed"
    }
    $r=@{name='Keys in AQUA';cwd="$root/Keys-clicks/play"} # Play walks from the start, and E works there too.
    New-Item $r.cwd -ItemType Directory | Out-Null
    Set-Content "$($r.cwd)/then.txt" "poses `"$($r.cwd -replace '\\','/')/poses.txt`"" -Encoding ascii
    $r.process=Start-Process $studio -WorkingDirectory "$root/Keys-clicks" -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --ui-test --project Projects/Examples/Examples.aqua-proj --open Levels/Keys.level --screenshot aqua-play --screenshot-frame 110 --clicks `"Play|key:E`" --then 100 `"$($r.cwd)/then.txt`""
    $null=$r.process.Handle
    Wait-All @($r)
    if((Read-Poses "$($r.cwd)/poses.txt")['Door'][1] -lt 4){throw 'E does not open the door in AQUA'}
    "$($r.name) passed"
}
if($features.name -contains 'Settings'){ # The menu with the keys, and with the mouse in windows of other shapes.
    $out="$root/Settings/out/Settings.exe"
    $runs=@(
        @{api='d3d11';w=1280;h=720;press='Tab|Left|Left|Down|Down|Down|Enter|Esc';sound=.9}
        @{api='vk';w=1600;h=900;click=@(35,-109),@(-232,60),@(0,166);sound=.5}
        @{api='gl';w=700;h=850;click=@(35,-109),@(-232,60);sound=.5})
    foreach($r in $runs){
        $r.cwd="$root/Settings/menu-$($r.api)";$r.name="Settings menu $($r.w) x $($r.h)"
        New-Item $r.cwd -ItemType Directory | Out-Null
        $scale=[Math]::Min($r.w/1280,$r.h/720)
        if($r.click){$r.press='Tab|'+(($r.click | ForEach-Object {[string]::Format([Globalization.CultureInfo]::InvariantCulture,'{0:f4},{1:f4}',.5+$_[0]*$scale/$r.w,.5+$_[1]*$scale/$r.h)}) -join '|')}
        $r.process=Start-Process $out "--$($r.api) --size $($r.w) $($r.h) --press `"$($r.press)`" --poses 260 --screenshot picture --screenshot-frame 280" -WorkingDirectory $r.cwd -WindowStyle Hidden -PassThru
        $null=$r.process.Handle
    }
    Wait-All $runs
    foreach($r in $runs){
        $door=(Read-Poses "$($r.cwd)/poses.txt")['Door'][1]
        if([Math]::Abs($door-4.5) -gt .01){throw "$($r.name): the door is at $door"}
        $kept=Get-Content "$($r.cwd)/Settings.txt" -Raw
        $sound=[float]::Parse(($kept -replace '(?s)^.*?sound (\S+).*$','$1'),[Globalization.CultureInfo]::InvariantCulture)
        if([Math]::Abs($sound-$r.sound) -gt .02){throw "$($r.name): the sound is $sound"}
        "$($r.name): $(if($r.click){'mouse'}else{'keys'}) passed"
    }
}
if($features.name -contains 'States'){ # What the mouse did to the graph.
    $made=(Get-Content "$root/States-clicks/Projects/Examples/Animations/Hero.states" -Raw) -replace "`r"
    foreach($part in '(?m)^way 2 3 0\.25 1$','(?m)^state 4 280 200 "(!|Jump!)" "walk" (?!0\.3 )\S+ 0 0$','(?m)^state 2 .*\nmix (?!3 )\S+ "wave"$'){if($made -notmatch $part){throw "States: the graph made with the mouse has no $part"}}
    if($made -match '(?m)^state 5 '){throw 'States: Undo kept the new state'}
}
if($features.name -contains 'Story'){ # What the mouse did to the graph, and the exported story to its end with the keys and with the mouse.
    $made=(Get-Content "$root/Story-clicks/Projects/Examples/Stories/Gate.story" -Raw) -replace "`r"
    foreach($part in 'node 5 goal \S+ \S+ 1 1\.5 "Place 1"','node 7 .*\nway 15 ""','node 15 say \S+ \S+ 0 0 "Mira" "Hello\n?"\nway 9 ""\n$'){if($made -notmatch $part){throw "Story: the graph made with the mouse has no $part"}}
    $runs=@(
        @{api='d3d11';press='Enter|Down|Enter|Enter'}
        @{api='vk';press='0.777,0.918|0.5,0.918|0.777,0.918'})
    foreach($r in $runs){
        $r.cwd="$root/Story/end-$($r.api)";$r.name="Story end $($r.api)"
        New-Item $r.cwd -ItemType Directory | Out-Null
        Set-Content "$($r.cwd)/route.txt" '0 13 3','0 40 0.001' -Encoding ascii
        $r.process=Start-Process "$root/Story/out/Story.exe" "--$($r.api) --route route.txt --press `"$($r.press)`" --poses 560 --screenshot picture --screenshot-frame 580" -WorkingDirectory $r.cwd -WindowStyle Hidden -PassThru
        $null=$r.process.Handle
    }
    Wait-All $runs
    foreach($r in $runs){
        $gate=(Read-Poses "$($r.cwd)/poses.txt")['Gate'][1]
        if([Math]::Abs($gate-4.4) -gt .01){throw "$($r.name): the gate is at $gate"}
        "$($r.name) passed"
    }
}
if($features.name -contains 'Platformer'){ # New project > 2D game, with each of its starts, and played at once.
    $runs=@(
        @{name='New platformer';clicks='';plane=1;has='Hero.png','Tiles.png','Far hills.png'}
        @{name='New game from above';clicks='above template|';plane=2;has='Hero.png','Tiles.png'}
        @{name='New empty 2D game';clicks='empty 2d|';plane=1;has=@('Soil.png');work='tiles|new tiles|supplied tiles|tiles Box|slide:view|Save|';cells=' 01(02)+03"'})
    foreach($r in $runs){
        $r.cwd="$root/$($r.name)"
        New-Item "$($r.cwd)/Runtime" -ItemType Directory | Out-Null
        New-Item "$($r.cwd)/.studio-test" -ItemType File | Out-Null
        Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$($r.cwd)/Runtime" -Recurse
        $clicks="new project|2d game|$($r.clicks)create project|tools|$(if($r.work){$r.work}else{"tools|"})Play"
        $r.process=Start-Process $studio -WorkingDirectory $r.cwd -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --hub --ui-test --screenshot aqua --screenshot-frame $(if($r.work){180}else{130}) --clicks `"$clicks`""
        $null=$r.process.Handle
    }
    Wait-All $runs
    foreach($r in $runs){
        $game="$($r.cwd)/Projects/My Project"
        $made=Get-Content "$game/Levels/Main.level" -Raw
        if($made -notmatch "(?m)^PLANE $($r.plane)" -or $made -match 'Runtime/assets'){throw "$($r.name): the level is wrong"}
        if($r.cells -and $made -notmatch $r.cells){throw "$($r.name): the tiles have the wrong edges"}
        foreach($f in $r.has){if(!(Test-Path "$game/Assets/Textures/$f") -or $made -notmatch [regex]::Escape($f)){throw "$($r.name): no $f"}}
        if((Get-Content "$($r.cwd)/Studio.log" -Raw) -match ' error +\[.*'){throw "$($r.name): $($Matches[0])"}
        "$($r.name) passed"
    }
}
"$($features.Count) example levels passed in AQUA and in exported games on Direct3D 11, Vulkan and OpenGL"
