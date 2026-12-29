# Runs the levels of Projects/Examples. For each one: AQUA edits it, undoes, redoes, saves and exports it, then plays a
# fixed number of steps. The exported game must have its objects in the same places after the same steps, on each graphics API.
param([string[]]$Only)
. "$PSScriptRoot/Testing.ps1"
# clicks: what the mouse does in the Inspector for the object `click`, after which the saved level needs clicked.
# edit: commands that change the level. has: what the saved level needs after undo and redo. frame: 1/60 s each. moves: what the poses must show.
$features=@(
    @{name='Detail';frame=2;edit='select "Small stone 1"','lod 0.5 nothing';has='^2 0\.1\d* 5$','^2 0.00499999989 0 ""$'
      click='Small stone 2';clicks='transform|material|show detail 3|slide:detail below 1|Undo|slide:detail below 1|Save'
      clicked='^4 0\.1\d* 4\n0 0\.5\d+ 1 ""$'
      moves={param($p) $p.Count -eq 20}}
    @{name='Particles';frame=90;edit='select Sparks','component Particles rate 60';has='^6 Particles .*rate 60 '
      click='Fountain';clicks='transform|slide:value burst|Undo|slide:value radius|Save'
      clicked='^8 Particles (?!.*burst).* radius 0?\.?[1-9]'
      moves={param($p) $p.Count -eq 9}}
    @{name='Navigation';frame=700;edit='select Courier','component Agent text Flag speed 2.5','walkable 1';has=' Agent .*speed 2\.5 ','^\d+ 0 "Flag"$'
      click='Walkable floor';clicks='transform|material|show walkable|slide:value width|Undo|slide:value radius|Save'
      clicked=' Navigation .*depth 24 height 8 radius .* width 24$'
      moves={param($p) (Test-Near $p['Courier'][0] 1.5 1) -and (Test-Near $p['Courier'][2] 9 1) -and (Test-Near $p['Climber'][1] 1.5 .05) -and (Test-Near $p['Climber'][0] -1 1)}}
    @{name='Keys';frame=60;edit='select Lever','component Press near 2.5';has='^5 Press .*near 2\.5','^\d+ 0 "Open or close the door"$'
      click='Target';clicks='transform|material|slide:value near|Undo|slide:value channel|Save'
      clicked='^6 Press (?!.*near [1-9]).*channel (?!2\b)'
      moves={param($p) $p['Door'][1] -eq 1.5 -and $p['Target'][1] -eq 1.5}}
    @{name='Movement';frame=60;edit='select Hero','component CharacterMovementComponent speed 4';has=' CharacterMovementComponent .*speed 4$','^\d+ 0 "Post"$'
      click='Jump pad';clicks='transform|material|slide:value height|Undo|slide:value height|Save'
      clicked=' JumpPadComponent 1 height (?!3$)'
      moves={param($p) (Test-Near $p['Hero'][1] 1 .05) -and $p['Guard'][0] -gt -7}}
    @{name='Actions';frame=60;edit='select Turret','component WeaponComponent every 2';has=' WeaponComponent .*every 2 ','^\d+ 0 "Shell"$'
      click='Belt';clicks='transform|material|slide:value x|Undo|slide:value z|Save'
      clicked=' ConveyorBeltComponent \d .*z (?!3$)'
      moves={param($p) (Test-Near $p['Hero'][1] 1 .05) -and (Test-Near $p['Crate'][1] .4 .05)}}
    @{name='Adventure';frame=60;edit='select Alarm','component TintComponent glow 4';has=' TintComponent .*glow 4 ','^\d+ 0 "coins 10 = spare 24"$'
      click='Craft';clicks='transform|material|slide:value force|Undo|slide:value height|Save'
      clicked=' HoverComponent \d .*height (?!1\.2)'
      moves={param($p) (Test-Near $p['Hero'][1] 1 .05) -and (Test-Near $p['Craft'][1] 1.2 .15)}}
    @{name='Playground';frame=60;edit='select Lift','component Move seconds 5';has=' Move .*seconds 5 ','^\d+ 0 "Drive the car"$'
      click='Car';clicks='transform|material|slide:value power|Undo|slide:value speed|Save'
      clicked=' WheeledVehicleComponent \d .*speed (?!25)'
      moves={param($p) (Test-Near $p['Hero'][1] 1 .05) -and (Test-Near $p['Car'][1] .55 .12) -and (Test-Near $p['Ship'][1] 1 .1) -and $p['Boat'][1] -gt 1}}
    @{name='Copies';frame=130;edit='select Builder','component GridPlacementComponent reach 9';has='^LEVEL\d+ 10 ',' GridPlacementComponent .*reach 9'
      click='Forest';clicks='transform|material|slide:value gap|Undo|slide:value slope|Save'
      clicked=' FoliageScatterComponent \d .*slope (?!35)'
      moves={param($p) (Test-Near $p['Tree'][1] .75 .05) -and $p['Ball'][1] -gt .2}} # The last ones with these names are copies.
    @{name='Crowd';frame=1200;edit='select Blue','component Agent speed 3';has='^7 Agent .*speed 3 ','^\d+ 0 "Red home"$'
      click='Red door';clicks='transform|material|slide:value wide|Undo|slide:value deep|Save'
      clicked='^10 SpawnerComponent \d .*deep (?!9)'
      moves={param($p) $p['Blue'][0] -gt 6 -and $p['Red'][0] -lt -6}}
    @{name='Minds';frame=300;edit='select Deer','component Senses sees 18';has='^\d+ Senses .*sees 18','^\d+ 2 "../Brains/Animal.brain"$'
      click='Mud';clicks='transform|material|slide:value cost|Undo|slide:value cost|Save'
      clicked='^\d+ Zone \d .*cost (?!8 )'
      moves={param($p) (Test-Near $p['Deer'][2] $p['Wolf 3'][2] 6) -and $p['Deer'][2] -lt -10 -and $p['Mia'][0] -lt -12.5 -and $p['Red 1'][0] -lt 8}}
    @{name='Rules';frame=300;edit='select "Car 2"','component Driver speed 8';has='^\d+ Driver .*speed 8','^\d+ 0 "../Brains/Three coins.brain"$'
      click='Rooms';clicks='transform|material|slide:value seed|Undo|slide:value rooms|Save'
      clicked='^\d+ Rooms \d .*rooms (?!6 )'
      moves={param($p) $r=[Math]::Sqrt($p['Car 3'][0]*$p['Car 3'][0]+$p['Car 3'][2]*$p['Car 3'][2]);$r -gt 31 -and $r -lt 37 -and !(Test-Near $p['Car 1'][2] 0 12) -and $p['Gate'][1] -eq 1.25}}
    @{name='Together';frame=60;edit='select "Second player"','component SecondPlayer reach 3';has=' SecondPlayer .*reach 3'
      click='Ball';clicks='transform|material|Save'
      clicked='^"Ball" '
      moves={param($p) (Test-Near $p['Second player'][1] .9 .1)}}
    @{name='Prefabs';frame=130;edit='select Foot','component Spin y 2';has='^PREFABS 3$','^3 2048 "Foot"$','^7 32 "Bulb"$','^-1 0 "Foot"$'
      click='Blue lamp';clicks='object menu|reset prefab|Undo|object menu|reset prefab|Save'
      clicked='(?s)^PREFABS 1$.*^-1 0 "Foot"$'
      moves={param($p) $p['Sign'][0] -gt 4.5 -and $p['Blue lamp'][0] -eq 0}}
    @{name='Settings';frame=60;edit='select Title','component Text text "Game settings" size 40';has='^TEXTS \d+$','^\d+ 0 "Game settings"$'
      click='Door switch';clicks='transform|material|slide:value x|Undo|slide:value y|text Toggle|type: now|slide:screen Title|Save|Play|key:Tab|screen Door switch'
      clicked='^11 Text .*x [1-9]\d* y 20$',' Toggle .* x 32 y (?!264$)','^\d+ 0 "Open.* now.*"$'
      moves={param($p) (Test-Near $p['Door'][1] 1.5 .01)}}
    @{name='Joints';frame=150;edit='select Cart','axis move z -1 1 position 0.5 200'
      has='^AXES 4$','^7 0  1 0 3 2 1 500 2 1  0 0 0 0 0 1000 2 1  1 -1 1 1 0.5 200 2 1 '
      click='Carousel';clicks='transform|material|body|joints|slide:target Turn y|Undo|slide:target Turn y|Save'
      clicked='^AXES 4\n3 0 (?!.* 0\.872\d* 5000).* 5000 '
      moves={param($p) (Test-Near $p['Carousel'][0] -6 .05) -and $p['Cart'][0] -gt 5 -and $p['Cart'][2] -gt 3.3 -and $p['Platform'][1] -lt 1.55 -and $p['Arm'][1] -lt 2.6}}
    @{name='Ragdoll';frame=200;edit='select Faller','component Ragdoll bend 40';has=' Ragdoll .*bend 40 '
      click='Target';clicks='transform|material|slide:value bend|Undo|slide:value mass|Save'
      clicked=' Ragdoll 2 channel 1 mass '
      moves={param($p) $p['Ball'][2] -lt 4.5}}
    @{name='Materials';frame=120;edit='select "Wood box"','physics 0 0.05 Assets/Materials/Ice.physics'
      click='Wood box';clicks='transform|material|body|slide:friction|Undo|detach physics|slide:friction|Save'
      clicked='^PHYSICS 8$'
      has='^PHYSICS 9$','^6 "../Assets/Materials/Ice.physics"$'
      moves={param($p) $p['Ice box'][2] -lt 5 -and $p['Wood box'][2] -lt 5 -and $p['Rubber box'][2] -gt 7 -and $p['Rubber ball'][1] -gt $p['Ice ball'][1]+.3}}
    @{name='Platformer';frame=200;edit='select Player','component Player2D jump 4';has=' Player2D .*jump 4 ','^PLANE 1$'
      click='Ground';clicks='tools|tiles|tile Slope up|tile Slope down|tiles Box|slide:view|tiles Erase|slide:view|Undo|Save'
      clicked='^PLANE 1$','^\d+ 0 "-1 -4 .*0101',' Tiles \d columns 8 falls 0 rises -1 '
      moves={param($p) (Test-Near $p['Player'][0] 3 .1) -and (Test-Near $p['Player'][1] .5 .1) -and $p['Lift'][0] -gt 33 -and (Test-Near $p['Crate 2'][1] 1.5 .05)}}
    @{name='Above';frame=200;edit='select "Crate 1"','component Sprite layer 2';has=' Sprite .*layer 2','^PLANE 2$'
      click='Player';clicks='transform|material|slide:value speed|Undo|slide:value jump|Save'
      clicked=' Player2D .*jump .*speed 5 '
      moves={param($p) (Test-Near $p['Player'][1] 0 .1) -and (Test-Near $p['Crate 1'][1] -3 .01) -and $p['Slime'][1] -lt 4}}
    @{name='Story';frame=60;edit='select Story','component Story once 0';has=' Story 1 once 0$','^11 0 "../Stories/Gate.story"$'
      click='Story';clicks='tools|story|story show all|story step 5|story New place on the map|view|story show all|story step 7|story + Say|story Words|type:Hello|story + Wait|story undo|Save'
      clicked='^"Place 1" "" "" -0\.7[89]'
      moves={param($p) (Test-Near $p['Gate'][1] 1.5 .01)}} # Nobody answers.
    @{name='Faces';frame=100;edit='select Smiler','component Shape value 0.8';has=' Shape .*value 0\.8','^\d+ \d+ "smile"$'
      click='Smiler';clicks='transform|material|slide:value value|Undo|text Shape|shape open|slide:value fade|Save'
      clicked=' Shape 3 channel 1 fade (?!0\.2 )','^\d+ \d+ "open"$'
      moves={param($p) $p.Count -ge 10}} # The faces are compared in the pictures.
    @{name='Wave';frame=120;edit='select Guard','component Clip fade 0.4';has='^5 Clip .*fade 0\.4','^5 2 "r_arm"$','^2 3 "r_arm"$'
      click='Hero';clicks='transform|material|slide:value fade|Undo|text Clip|bone r_fore|slide:value speed|Save'
      clicked='^2 Clip 3 channel 2 clip 2 speed ','^2 3 "r_fore"$'
      moves={param($p) $p['Guard'][2] -gt 1 -and $p['Guard'][2] -lt 5}} # The arms are compared in the pictures.
    @{name='States';frame=200;edit='select Guard','component StateGraph face 0';has=' StateGraph 1 face 0$','^2 1 "../Animations/Hero.states"$','^5 1 "../Animations/Guard.states"$'
      click='Hero';clicks='tools|state graph|state way 3|state end|state + State|state undo|state 4|state name|type:!|slide:state Speed|state 2|state + mix|slide:state For|slide:state To the right|transform|slide:value distance|Save'
      clicked=' Avatar 1 distance (?!3\.5)'
      moves={param($p) $p['Guard'][2] -gt 3 -and $p['Guard'][2] -lt 7 -and (Test-Near $p['Guard'][0] 3 .01)}}
)
if($Only){$features=@($features | Where-Object {$_.name -in $Only})}
if(!$features){throw "No example level is named $Only"}
$examples="$root/Examples"
Copy-Item "$EngineRoot/Projects/Examples" $examples -Recurse
foreach($f in Get-ChildItem "$examples/Levels"){[IO.File]::WriteAllText($f.FullName,(Read-Text $f.FullName).Replace('../../../Runtime','../../Runtime'))} # A run has its game one folder higher.
Wait-Runs @(foreach($f in $features){
    Start-Aqua $f.name -Game $examples -Level $f.name -Commands (@($f.edit)+'undo','redo','save',"export ../out $($f.name)",'play',"step $(2*$f.frame)",'poses ../poses.txt')
    Start-Aqua "$($f.name)-clicks" -Game $examples -Level $f.name -Commands "select `"$($f.click)`"" -Clicks $f.clicks
})
foreach($f in $features){
    Assert-File "$root/$($f.name)/Studio.log" $null ' error +\[.*'
    Assert-File "$root/$($f.name)-clicks/Game/Levels/$($f.name).level" $f.clicked
    Assert-File "$root/$($f.name)/Game/Levels/$($f.name).level" $f.has
}
$games=@(foreach($f in $features){foreach($api in $apis){@{level=$f.name;frame=$f.frame;api=$api}}})
for($i=0;$i -lt $games.Count;$i+=6){ # Six at a time.
    Wait-Runs @(foreach($g in $games[$i..([Math]::Min($i+5,$games.Count-1))]){
        Start-Game "$($g.level)-$($g.api)" "$root/$($g.level)/out/$($g.level).exe" "--poses $($g.frame)" -Frame ($g.frame+20) -Api $g.api
    })
}
foreach($f in $features){
    $want=Read-Poses "$root/$($f.name)/poses.txt"
    if(!(& $f.moves $want)){throw "$($f.name): wrong places: $($want.GetEnumerator() | ForEach-Object {"$($_.Key) $($_.Value[0..2])"})"}
    $far=0
    $views=foreach($api in $apis){
        $have=Read-Poses "$root/$($f.name)-$api/poses.txt"
        foreach($name in $want.Keys | Where-Object {$_ -notmatch '^Player start'}){
            foreach($k in 0..2){$far=[Math]::Max($far,[Math]::Abs($want[$name][$k]-$have[$name][$k]))}
        }
        if($far -gt .01){throw "$($f.name) on $api does not agree with AQUA: $far m"}
        ,[Picture]::Middle("$root/$($f.name)-$api/picture.tga")
    }
    $vk,$gl=[Picture]::Differ($views[0],$views[1]),[Picture]::Differ($views[0],$views[2])
    if($vk -gt 1 -or $gl -gt 1){throw "$($f.name): the pictures do not agree: $vk $gl"}
    '{0}: AQUA and the game agree to {1:n4} m. Picture differences, 0 to 255: Vulkan {2:n2}, OpenGL {3:n2}' -f $f.name,$far,$vk,$gl
}
# Plays an exported level with keys and the mouse, once for each case, and gives its poses in it.
function Invoke-Cases($level,$cases,$at,$flags){
    Wait-Runs @(foreach($c in $cases){
        $c.name="$level with $($c.press.Replace('|',' ')) on $($c.api)"
        $c.run=Start-Game "$level-press-$($c.api)" "$root/$level/out/$level.exe" "$flags $($c.size) --press `"$($c.press)`" --poses $(if($c.at){$c.at}else{$at})" -Frame ($at+20) -Api $c.api
        $c.run
    })
    foreach($c in $cases){$c.poses=Read-Poses "$($c.run.cwd)/poses.txt"}
}
if($features.name -contains 'Keys'){ # E at the lever opens the door until the next press. A click only moves the target while it is down.
    $cases=@{api='d3d11';press='E|0.5,0.5';door=4.5},@{api='vk';press='E|Up|E';door=1.5},@{api='gl';press='0.5,0.5';door=1.5;at=38;up=$true}
    Invoke-Cases Keys $cases 160
    foreach($c in $cases){
        $door,$target=foreach($name in 'Door','Target'){$c.poses[$name][1]}
        if(!(Test-Near $door $c.door .01) -or ($target -gt 1.51) -ne [bool]$c.up){throw "$($c.name): the door is at $door, the target at $target"}
        $felt=@(Get-Content "$($c.run.cwd)/rumble.log" -ErrorAction SilentlyContinue).Count # Only the lever has a Rumble, for 0.6 s after each E that opens the door.
        if(($c.press -like 'E*') -ne ($felt -gt 25 -and $felt -lt 45)){throw "$($c.name): vibration in $felt frames"}
        "$($c.name) passed"
    }
    # Play walks from the start, and E works there too.
    Invoke-Aqua play '--project Game' -Folder "$root/Keys-clicks" -Frame 110 -Clicks 'Play|key:E' -Then 100,'poses ../play-poses.txt'
    if((Read-Poses "$root/Keys-clicks/play-poses.txt")['Door'][1] -lt 4){throw 'E does not open the door in AQUA'}
    'Keys in AQUA passed'
}
if($features.name -contains 'Settings'){ # The menu with the keys, and with the mouse in windows of other shapes.
    $cases=@{api='d3d11';w=1280;h=720;press='Tab|Left|Left|Down|Down|Down|Enter|Esc';sound=.9},
        @{api='d3d12';w=1280;h=720;press='PadBack|stick:-1,0|-|PadLeft|PadDown|PadDown|PadDown|PadA|PadB';sound=.9},
        @{api='vk';w=1600;h=900;click=@(35,-109),@(-232,60),@(0,166);sound=.5},
        @{api='gl';w=700;h=850;click=@(35,-109),@(-232,60);sound=.5}
    foreach($c in $cases){
        $c.size="--size $($c.w) $($c.h)"
        $scale=[Math]::Min($c.w/1280,$c.h/720)
        if($c.click){$c.press=@('Tab')+($c.click | ForEach-Object {"$([Math]::Round(.5+$_[0]*$scale/$c.w,4)),$([Math]::Round(.5+$_[1]*$scale/$c.h,4))"}) -join '|'}
    }
    Invoke-Cases Settings $cases 260
    foreach($c in $cases){
        $door=$c.poses['Door'][1]
        if(!(Test-Near $door 4.5 .01)){throw "$($c.name): the door is at $door"}
        $sound=(Read-Text "$($c.run.cwd)/Settings.txt") -replace '(?s)^.*?sound (\S+).*$','$1'
        if(!(Test-Near $sound $c.sound .02)){throw "$($c.name): the sound is $sound"}
        "$($c.name), $($c.w) x $($c.h), passed"
    }
}
if($features.name -contains 'States'){ # What the mouse did to the graph. Undo took the new state 5 away.
    Assert-File "$root/States-clicks/Game/Animations/Hero.states" '^way 2 3 0\.25 1$','^state 4 280 200 "(!|Jump!)" "walk" (?!0\.3 )\S+ 0 0$','^state 2 .*\ngo (?!3 )\S+ (?!0 )\S+ "wave"$' '^state 5 '
}
if($features.name -contains 'Story'){ # What the mouse did to the graph, and the exported story to its end with the keys and with the mouse.
    Assert-File "$root/Story-clicks/Game/Stories/Gate.story" 'node 5 goal \S+ \S+ 1 1\.5 "Place 1"','node 7 .*\nway 15 ""','node 15 say \S+ \S+ 0 0 "Mira" "Hello\n?"\nway 9 ""\n\z'
    Set-Content "$root/route.txt" '0 13 3','0 40 0.001' -Encoding ascii
    $cases=@{api='d3d11';press='Enter|Down|Enter|Enter'},@{api='vk';press='0.777,0.918|0.5,0.871|0.777,0.918'},@{api='gl';press='PadA|PadDown|PadA|PadA'}
    Invoke-Cases Story $cases 560 '--route ../route.txt'
    foreach($c in $cases){
        $gate=$c.poses['Gate'][1]
        if(!(Test-Near $gate 4.4 .01)){throw "$($c.name): the gate is at $gate"}
        "$($c.name) passed"
    }
}
if($features.name -contains 'Platformer'){ # New project > 2D game, with each of its starts, and played at once.
    $cases=@{name='New platformer';plane=1;has='Hero.png','Tiles.png','Far hills.png'},
        @{name='New game from above';clicks='above template|';plane=2;has='Hero.png','Tiles.png'},
        @{name='New empty 2D game';clicks='empty 2d|';plane=1;has='Soil.png';work='tiles|new tiles|supplied tiles|tiles Box|box:610,268,730,268|Save';cells=' 01(02)+03"'} # The tiles have the right edges.
    Wait-Runs @(foreach($c in $cases){Start-Aqua $c.name '--hub' -Folder "$root/$($c.name)" -Clicks "new project|2d game|$($c.clicks)create project|tools|$(if($c.work){$c.work}else{'tools'})|Play"})
    foreach($c in $cases){
        $game="$root/$($c.name)/Projects/My Project"
        Assert-File "$game/Levels/Main.level" (@("^PLANE $($c.plane)")+$c.has+$c.cells) 'Runtime/assets'
        foreach($file in $c.has){if(!(Test-Path "$game/Assets/Textures/$file")){throw "$($c.name): no $file"}}
        Assert-File "$root/$($c.name)/Studio.log" $null ' error +\[.*'
        "$($c.name) passed"
    }
}
"$($features.Count) example levels passed in AQUA and in exported games on Direct3D 11, Vulkan and OpenGL"
