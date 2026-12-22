# A street with a lamp, a shelter, sounds of the night and rain. One day takes 24 seconds. AQUA and an exported game on each graphics API
# must show the same evening. -Visible measures the graphics card with and without the lamp's shadows and the rain.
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
# One second of a tone, 8 bits.
$tone=New-Object byte[] 22050
for($i=0;$i -lt $tone.Length;$i++){$tone[$i]=128+20*[math]::Sin($i*.9)*[math]::Sin($i*.004)}
$wav=[IO.File]::Create("$root/Game/Assets/crickets.wav");$w=New-Object IO.BinaryWriter $wav
$w.Write([Text.Encoding]::ASCII.GetBytes('RIFF'));$w.Write([int](36+$tone.Length));$w.Write([Text.Encoding]::ASCII.GetBytes('WAVEfmt '));$w.Write([int]16);$w.Write([int16]1);$w.Write([int16]1)
$w.Write([int]22050);$w.Write([int]22050);$w.Write([int16]1);$w.Write([int16]8);$w.Write([Text.Encoding]::ASCII.GetBytes('data'));$w.Write([int]$tone.Length);$w.Write($tone);$w.Close()
# Name, position, scale, color, body, casts shadows.
$objects=@(
    @('Player start','0 0.1 -9','1 1 1','1 1 1',0,1),@('Sky','0 0 0','1 1 1','1 1 1',0,1),@('Street','0 -0.5 0','60 1 60','0.35 0.35 0.37',1,1),
    @('Roof','-4 3 2','5 0.2 5','0.5 0.3 0.25',1,1),@('Post A','-6.3 1.5 -0.3','0.2 3 0.2','0.5 0.3 0.25',1,1),@('Post B','-1.7 1.5 -0.3','0.2 3 0.2','0.5 0.3 0.25',1,1),
    @('Post C','-6.3 1.5 4.3','0.2 3 0.2','0.5 0.3 0.25',1,1),@('Post D','-1.7 1.5 4.3','0.2 3 0.2','0.5 0.3 0.25',1,1),
    @('Crate','1.2 0.5 -1.5','1 1 1','0.6 0.45 0.25',1,1),@('Tall crate','3.4 1 1.5','1 2 1','0.6 0.45 0.25',1,1),@('Pole','2 1.75 0.6','0.1 3.5 0.1','0.2 0.2 0.2',1,1),
    @('House','6 3 10','8 6 6','0.6 0.6 0.55',1,1),@('Bulb','2 3.6 0','0.2 0.2 0.2','1 0.9 0.6',0,0))
$rows=foreach($o in $objects){"`"$($o[0])`" `"@box`" `"`" $($o[1]) 0 0 0 $($o[2]) $($o[3]) 0 0.8 $($o[4]) 1 0.5 0.2 1 $($o[5]) -1 `"`" `"`" `"`" `"`" 0 0 0 1 1 `"`" `"`" 0 65535 0"}
function Save-Street($file,$shadows,$rain){
    [IO.File]::WriteAllText("$root/Game/Levels/$file.level","LEVEL9 $($objects.Count) 0.55 1 0.4 3.4 60 1 1 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 `"`"`n1 2 3.4 0 0 -1 0 1 0.72 0.4 30 14 0.35 0.5`n$($rows -join "`n")`nASSETS 0`nCOMPONENTS 2`n1 Day 3 channel 7 hour 16 minutes 0.4`n1 Weather 3 channel 7 fade 2 rain $rain`nSOUNDS 1`n12 `"../Assets/crickets.wav`" 2 1 7 1 25`nLAMPS 1 1 1 1`n0 $shadows 7`n")
}
Save-Street 'Street' 1 1
Save-Street 'Plain' 0 0
function Start-Studio($run,$level,$commands,$then,$frame,$shot){
    Set-Content "$root/$run.txt" $commands -Encoding ascii
    Set-Content "$root/$run-then.txt" $then -Encoding ascii
    New-Item "$root/$run" -ItemType Directory | Out-Null
    Copy-Item "$root/Game" "$root/$run/Game" -Recurse
    Copy-Item "$root/Runtime","$root/build","$root/ThirdParty" "$root/$run" -Recurse
    [IO.File]::WriteAllText("$root/$run/Game/Game.aqua-proj","PROJECT1 `"Street`" `"Levels/$level.level`"`n") # An export begins here.
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory "$root/$run" -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --project Game/Game.aqua-proj --open Levels/$level.level --screenshot $run --screenshot-frame $shot --run ../../$run.txt --then $frame ../../$run-then.txt"
    $null=$p.Handle
    @{name=$run;process=$p}
}
function Wait-All($runs){
    foreach($r in $runs){if(!$r.process.WaitForExit(60000)){$runs | ForEach-Object {if(!$_.process.HasExited){$_.process.Kill()}};throw "$($r.name) did not finish"}}
    foreach($r in $runs){if($r.process.ExitCode){throw "$($r.name) failed: $(Get-Content "$root/$($r.name)/player-error.txt" -ErrorAction SilentlyContinue)"}}
}
# Stop must bring back the day. The picture of play is taken at 22:00, 360 steps after 16:00.
Wait-All @((Start-Studio 'play' 'Street' "goto 0 1.7 -9`nturn 0`nwalk" '' 100000 372),(Start-Studio 'stop' 'Street' "play" "stop`nselect Roof`nsave" 300 400),
    (Start-Studio 'export' 'Street' 'export "../out/Street" "Street"' '' 100000 60),(Start-Studio 'plain' 'Plain' 'export "../out/Plain" "Plain"' '' 100000 60))
$saved=Get-Content "$root/stop/Game/Levels/Street.level" -TotalCount 2
if($saved[1].Split(' ')[10] -ne '30'){throw "Playing changed the lamp: $($saved[1])"}
$after=$saved[0].Split(' ')
if([math]::Abs([double]$after[3]-1) -gt .001 -or [math]::Abs([double]$after[5]-3.4) -gt .001){throw "Playing changed the sun: $after"}
Set-Content "$root/route.txt" "0 -6 0.1" -Encoding ascii
function Start-Game($name,$game,$api,$frame,$more=''){
    New-Item "$root/$name" -ItemType Directory | Out-Null
    $exe=if($game -eq 'Plain'){"$root/plain/out/Plain/Plain.exe"}else{"$root/export/out/Street/Street.exe"}
    $p=Start-Process $exe "--$api --screenshot $name --screenshot-frame $frame $more" -WorkingDirectory "$root/$name" -WindowStyle $(if($Visible){'Normal'}else{'Hidden'}) -PassThru
    $null=$p.Handle
    @{name=$name;process=$p}
}
Wait-All @((Start-Game 'noon' 'Street' 'd3d11' 5),(Start-Game 'dusk' 'Street' 'd3d11' 100),(Start-Game 'night-d3d11' 'Street' 'd3d11' 360),(Start-Game 'night-vk' 'Street' 'vk' 360),(Start-Game 'night-gl' 'Street' 'gl' 360))
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.IO;
public static class Picture {
    // The middle of a .tga file, as high as the picture and just as wide, in 48 x 48 squares of mean brightness.
    public static double[] Middle(string file,int left,int top,int width,int height){
        var b=File.ReadAllBytes(file); int w=b[12]|b[13]<<8,h=b[14]|b[15]<<8,s=b[16]/8,at=18+b[0]; bool down=(b[17]&32)!=0;
        if(b[2]!=2) throw new Exception("Not a plain .tga file");
        if(width==0){width=w;height=h;}
        var r=new double[48*48]; int x0=left+(width-height)/2;
        for(int y=0;y<48;y++)for(int x=0;x<48;x++){
            double sum=0;int n=0;
            for(int v=top+y*height/48;v<top+(y+1)*height/48;v++)for(int u=x0+x*height/48;u<x0+(x+1)*height/48;u++){
                int p=at+((down?v:h-1-v)*w+u)*s; sum+=b[p]+b[p+1]+b[p+2]; n+=3;
            }
            r[y*48+x]=sum/n;
        }
        return r;
    }
    public static double Differ(double[] a,double[] b){double s=0;for(int i=0;i<a.Length;i++)s+=Math.Abs(a[i]-b[i]);return s/a.Length;}
    public static double Mean(double[] a){double s=0;foreach(var v in a)s+=v;return s/a.Length;}
}
'@
$night=[Picture]::Middle("$root/night-d3d11/night-d3d11.tga",0,0,0,0)
$noon=[Picture]::Middle("$root/noon/noon.tga",0,0,0,0)
$dusk=[Picture]::Middle("$root/dusk/dusk.tga",0,0,0,0)
if(!([Picture]::Mean($noon) -gt [Picture]::Mean($dusk)*1.5 -and [Picture]::Mean($dusk) -gt [Picture]::Mean($night)*1.3)){throw "Evening does not get darker: $([Picture]::Mean($noon)), $([Picture]::Mean($dusk)), $([Picture]::Mean($night))"}
$others=@{'night-vk'=[Picture]::Middle("$root/night-vk/night-vk.tga",0,0,0,0);'night-gl'=[Picture]::Middle("$root/night-gl/night-gl.tga",0,0,0,0);'AQUA'=[Picture]::Middle("$root/play/Game/play.tga",232,122,763,314)}
$differences=foreach($name in $others.Keys){
    $by=[Picture]::Differ($night,$others[$name])
    if($by -gt 4){throw "$name shows another night: $by"}
    '{0} {1:n2}' -f $name,$by
}
if([Picture]::Differ($night,$dusk) -lt 12){throw 'The comparison cannot tell night from dusk'}
# The whole evening and night. Lamps, sounds and rain come at 18:00.
$runs=foreach($api in 'd3d11','vk','gl'){foreach($game in 'Street','Plain'){
    $run=Start-Game "$game-$api" $game $api 1000000 '--route ../route.txt'
    if($Visible){$null=$run.process.WaitForExit(60000)} # One after the other: they share the graphics card.
    $run
}}
Wait-All $runs
function Get-Middle($values){$v=@($values | Sort-Object);$v[[int][math]::Floor($v.Count/2)]}
$report=foreach($api in 'd3d11','vk','gl'){
    $cost=@{}
    foreach($game in 'Street','Plain'){
        # Column 1 and 2: ms of the program and with the driver, 13: ms of the graphics card, then sounds, hour and rain.
        $rows=@(Get-Content "$root/$game-$api/route.log" | ForEach-Object {,[double[]]($_ -split ' ')})
        $day=@($rows | Where-Object {$_[15] -gt 17 -and $_[15] -lt 17.9}); $late=@($rows | Where-Object {$_[15] -gt 21 -and $_[15] -lt 24})
        if(!$day.Count -or !$late.Count){throw "$game-$api did not live through the evening"}
        if(@($day | Where-Object {$_[14] -ne 0}).Count -or @($late | Where-Object {$_[14] -ne 1}).Count){throw "$game-$api does not play the sound of the night at night only"}
        if($game -eq 'Street' -and (@($day | Where-Object {$_[16] -ne 0}).Count -or @($late | Where-Object {$_[16] -ne 1}).Count)){throw "$api does not rain at night only"}
        if($game -eq 'Plain' -and @($rows | Where-Object {$_[16] -ne 0}).Count){throw 'It rains in the game without rain'}
        $cost[$game]=Get-Middle ($late | ForEach-Object {$_[13]})
        $cost["$game program"]=Get-Middle ($late | ForEach-Object {$_[1]})
        $cost["$game worst"]=($rows[20..($rows.Count-1)] | ForEach-Object {$_[$(if($Visible){2}else{1})]} | Measure-Object -Maximum).Maximum
    }
    '{0}: graphics card {1:n3} ms, {2:n3} ms without lamp shadows and rain; program {3:n2} and {4:n2} ms; worst frame {5:n1} ms' -f $api,$cost.Street,$cost.Plain,$cost['Street program'],$cost['Plain program'],$cost['Street worst']
}
$report
"Day, night, lamp shadows, rain and sounds passed in AQUA and on Direct3D 11, Vulkan and OpenGL. Differences from Direct3D 11, 0 to 255: $($differences -join ', ')"
