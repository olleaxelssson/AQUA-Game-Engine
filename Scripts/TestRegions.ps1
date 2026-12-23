# A world of nine regions in a line, 1 km long. Plays it in AQUA, exports it, and lets the player go to the end and back on each graphics API.
# Windows slows down programs in hidden windows. Use -Visible to measure the time of whole frames.
param([switch]$Visible)
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/build/cmake/bgfx","$root/Runtime","$root/Game/Levels","$root/Game/Assets" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
Copy-Item "$EngineRoot/build/cmake/bgfx/Player.exe","$EngineRoot/build/cmake/bgfx/redist" "$root/build/cmake/bgfx" -Recurse
foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
    $to=$root+$license.FullName.Substring($EngineRoot.Length)
    New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
    Copy-Item $license.FullName $to
}
# Name, model, texture, position, scale, body, collider for the exact mesh (5) or -1, trigger.
function Save-Level($file,$objects,$tail){
    $rows=foreach($o in $objects){"`"$($o[0])`" `"$($o[1])`" `"$($o[2])`" $($o[3]) 0 0 0 $($o[4]) 0.6 0.6 0.6 0 0.9 $($o[5]) 1 0.5 0.2 1 1 -1 `"`" `"`" `"`" `"`" 0 0 0 1 1 `"`" `"`" 0 65535 $($o[6])"}
    [IO.File]::WriteAllText("$root/Game/Levels/$file.level","LEVEL9 $(@($objects).Count) 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 `"`"`n$($rows -join "`n")`nASSETS 0`n$tail")
}
# Each region has its own floor, 160 solid objects, a model and a texture of 1024 x 1024 of its own. The first has a coin on the way.
$random=New-Object Random 5
$pixels=New-Object byte[] (1024*1024*3)
$head=[Text.Encoding]::ASCII.GetBytes("P6`n1024 1024`n255`n")
foreach($k in 0..8){
    $random.NextBytes($pixels)
    [IO.File]::WriteAllBytes("$root/Game/Assets/noise$k.ppm",$head+$pixels)
    Copy-Item "$EngineRoot/Runtime/assets/crystal.obj" "$root/Game/Assets/crystal$k.obj"
    $objects=@(,@("Floor $k",'@box',"../Assets/noise$k.ppm",'0 -0.5 0','60 1 120',1,0))
    foreach($i in 0..159){
        $x=(4+($i%8)*3)*$(if($i -band 8){-1}else{1}); $z=-57+[math]::Floor($i/16)*12+($i%5)
        $objects+=,@("Stone $i",$(if($i%4){'@box'}else{"../Assets/crystal$k.obj"}),'',"$x 1 $z",'1 2 1',$(if($i%10 -eq 1){2}else{1}),0)
    }
    $tail=''
    if($k -eq 0){$objects+=,@('Coin','@box','','0 0.5 20','1 1 1',1,1); $tail="COMPONENTS 1`n161 Vanish 0`n"}
    Save-Level "Part$k" $objects $tail
}
$objects=@(,@('Player start','@box','','0 0.1 0','1 1 1',0,0)); $tail="COMPONENTS 9`n"; $files="FILES 9`n"
foreach($k in 0..8){
    $objects+=,@("Region $k",'','',"0 0 $($k*120)",'1 1 1',0,0)
    $tail+="$($k+1) Region 1 distance 100`n"; $files+="$($k+1) 0 `"Part$k.level`"`n"
}
Save-Level 'World' $objects ($tail+$files)
[IO.File]::WriteAllText("$root/Game/Game.aqua-proj","PROJECT1 `"Long World`" `"Levels/World.level`"`n")
$world=[IO.File]::ReadAllText("$root/Game/Levels/World.level")
function Invoke-Studio($run,$commands,$then){
    Set-Content "$root/$run.txt" $commands -Encoding ascii
    Set-Content "$root/$run-then.txt" $then -Encoding ascii
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project Game/Game.aqua-proj --open Levels/World.level --screenshot $run --screenshot-frame 200 --run ../$run.txt --then 120 ../$run-then.txt"
    $null=$p.Handle
    if(!$p.WaitForExit(40000)){$p.Kill();throw "Studio did not finish: $run"}
    if($p.ExitCode){throw "Studio failed: $run"}
    Get-Content "$root/Studio.log" -Raw
}
$log=Invoke-Studio 'play' "goto 0 1 0`nwalk" "stop`nselect `"Region 3`"`nsave"
if($log -notmatch 'Loaded .*Part0.level: 162 objects' -or $log -notmatch 'Loaded .*Part0.level' -or $log -match 'Loaded .*Part2.level'){throw "AQUA loaded other regions: $log"}
if($log -match '\serror\s' -or $log -notmatch 'Saved'){throw "Stop did not bring back the scene: $log"}
$after=[IO.File]::ReadAllText("$root/Game/Levels/World.level")
if($after.Split("`n")[0] -notmatch '^LEVEL9 10 ' -or $after -match 'Stone'){throw 'Playing changed the scene'}
$log=Invoke-Studio 'export' 'export "../out/Long World" "Long World"' ''
& "$PSScriptRoot/Unpack.ps1" "$root/out/Long World/data.pack" "$root/unpacked"
if(@(Get-ChildItem "$root/unpacked" -Filter *.level).Count -ne 10){throw "The export does not have all regions: $log"}
Set-Content "$root/route.txt" "0 900 60`n0 0 60" -Encoding ascii
$runs=foreach($api in 'd3d11','vk','gl'){
    New-Item "$root/$api" -ItemType Directory | Out-Null
    $p=Start-Process "$root/out/Long World/Long World.exe" "--$api --route ../route.txt --screenshot $api --screenshot-frame 1000000" -WorkingDirectory "$root/$api" -WindowStyle $(if($Visible){'Normal'}else{'Hidden'}) -PassThru
    $null=$p.Handle
    if($Visible){$null=$p.WaitForExit(60000)} # One after the other: they share the graphics card.
    @{api=$api;process=$p}
}
foreach($r in $runs){if(!$r.process.WaitForExit(90000)){$runs | ForEach-Object {if(!$_.process.HasExited){$_.process.Kill()}};throw "$($r.api) did not finish"}}
$column=if($Visible){2}else{1}
$report=foreach($r in $runs){
    $api=$r.api;$p=$r.process
    if($p.ExitCode){throw "$api failed: $(Get-Content "$root/$api/player-error.txt" -ErrorAction SilentlyContinue)"}
    # Frame, ms of the program, ms with the driver, feet, regions, waits, objects, MB, vertex buffers, hidden objects, next point.
    $rows=@(Get-Content "$root/$api/route.log" | ForEach-Object {,[double[]]($_ -split ' ')})
    $fell=@($rows | Where-Object {$_[4] -lt -.2}).Count
    $most=($rows | ForEach-Object {$_[6]} | Measure-Object -Maximum).Maximum
    $objects=($rows | ForEach-Object {$_[8]} | Measure-Object -Maximum).Maximum
    $end=$rows[-1]
    if($fell){throw "$api fell through the world in $fell frames"}
    if($most -gt 3 -or $objects -gt 500){throw "$api had $most regions and $objects objects at once"}
    if(!($rows | Where-Object {$_[5] -gt 895})){throw "$api did not reach the end"}
    $away=@($rows | Where-Object {$_[5] -gt 400})[0]
    if($away[11] -ne 0 -or $end[11] -ne 1){throw "$api forgot the coin: $($away[11]) and $($end[11]) hidden"}
    # The same place, before and after. The world must not grow.
    $before=@($rows | Where-Object {$_[5] -gt 300 -and $_[12] -eq 0})[0]; $again=@($rows | Where-Object {$_[5] -lt 300 -and $_[12] -eq 1})[0]
    if($again[9] -gt $before[9]+60 -or [math]::Abs($again[10]-$before[10]) -gt 4){throw "$api uses more memory after the trip: $($before[9]) and $($again[9]) MB, $($before[10]) and $($again[10]) buffers"}
    $changes=New-Object System.Collections.ArrayList; $calm=New-Object System.Collections.ArrayList
    for($i=5;$i -lt $rows.Count;$i++){
        $near=$false
        for($k=[math]::Max(1,$i-12);$k -le $i;$k++){if($rows[$k][6] -ne $rows[$k-1][6]){$near=$true}}
        if($near){$null=$changes.Add($rows[$i][$column])}else{$null=$calm.Add($rows[$i][$column])}
    }
    $c=$calm | Sort-Object; $b=$changes | Sort-Object
    "$(if($Visible){'Whole frames'}else{'Program only'}), "+'{0}: calm {1:n2} ms (99%: {2:n2}), at a change {3:n2} ms (worst {4:n1}), {5} waits, {6} and {7} MB' -f $api,$c[[int]($c.Count/2)],$c[[int]($c.Count*.99)],$b[[int]($b.Count/2)],$b[-1],$end[7],$before[9],$again[9]
}
$report
'Regions in AQUA, Stop, export, 1.8 km of walking without a hole, a remembered change and steady memory passed on Direct3D 11, Vulkan and OpenGL'
