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
    @{name='Settings';frame=60;edit='select Title','component Text text "Game settings" size 40';has='(?m)^TEXTS \d+$','(?m)^\d+ 0 "Game settings"$'
      click='Door switch';clicks='transform|material|slide:value x|Undo|slide:value y|text Toggle|type: now|Save|Play|key:Tab|screen Door switch'
      clicked='(?m) Toggle .* x 32 y (?!264$)','(?m)^\d+ 0 "Open.* now.*"$'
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
"$($features.Count) example levels passed in AQUA and in exported games on Direct3D 11, Vulkan and OpenGL"
