# Builds a scene with solid plants, a motor and a joint that breaks in AQUA, exports it, and walks into the plants in the game.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
Write-Output $root
New-Item "$root/build/cmake/bgfx","$root/Runtime" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
Copy-Item "$EngineRoot/build/cmake/bgfx/Player.exe","$EngineRoot/build/cmake/bgfx/redist" "$root/build/cmake/bgfx" -Recurse
foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
    $to=$root+$license.FullName.Substring($EngineRoot.Length)
    New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
    Copy-Item $license.FullName $to
}
function Invoke-Studio($run,$level,$commands){
    Set-Content "$root/$run.txt" $commands -Encoding ascii
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --open $level --screenshot $run --screenshot-frame 90 --run $run.txt"
    $null=$p.Handle
    if(!$p.WaitForExit(40000)){$p.Kill();throw "Studio did not finish: $run"}
    if($p.ExitCode){throw "Studio failed: $run"}
    $log=Get-Content "$root/Studio.log" -Raw
    if($log -match '\[error\]|Unknown|Usage'){throw "$run : $log"}
    $log
}
# Name, place, size, body (0 none, 1 static, 2 dynamic), mass, visible.
$objects=@('Player start','0 0 -14','1 1 1',0,1,1),@('Tree','200 0 0','0.2 6 0.2',0,1,0),@('Arm','10 3 -10','3 0.2 0.2',2,2,1),@('Lamp','-10 6 -10','0.5 0.5 0.5',2,20,1)
$rows=foreach($o in $objects){"`"$($o[0])`" `"@box`" `"`" $($o[1]) 0 0 0 $($o[2]) 0.5 0.5 0.5 0 0.9 $($o[3]) $($o[4]) 0.5 0.2 $($o[5]) 1 -1 `"`" `"`" `"`" `"`" 0 0 0 1 1 `"`" `"`" 0 65535 0"}
[IO.File]::WriteAllText("$root/Wood.level","LEVEL9 4 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 `"`"`n$($rows -join "`n")`nASSETS 0`n")
foreach($trunk in '0.3','0'){
    $name=if($trunk -eq '0'){'Soft'}else{'Solid'}
    Copy-Item "$root/Wood.level" "$root/$name.level"
    $log=Invoke-Studio $name "$name.level" "select Arm`njoint hinge`ncomponent Motor turn 45`nselect Lamp`njoint rope`ncomponent Break force 100`nterrain 32 60`nplants Tree 0.8 1 1 1 300 $trunk`nplant 1 0 0 5 4`nsave`nexport out/$name $name"
    if($log -notmatch 'Planted [5-9]\d' -or $log -notmatch 'Exported'){throw "$name : $log"}
}
Set-Content "$root/route.txt" '0 20 4' -Encoding ascii
$games=foreach($name in 'Solid','Soft'){foreach($api in 'd3d11','vk','gl'){
    New-Item "$root/$name-$api" -ItemType Directory | Out-Null
    $p=Start-Process "$root/out/$name/$name.exe" "--$api --route ../route.txt --progress --screenshot picture --screenshot-frame 100000" -WorkingDirectory "$root/$name-$api" -WindowStyle Hidden -PassThru
    $null=$p.Handle
    @{name=$name;api=$api;cwd="$root/$name-$api";process=$p}
}}
foreach($g in $games){
    # Around the wood would also reach the end, so a blocked player walks on the spot. 12 s are enough for the 34 m at 4 m/s.
    $limit=(Get-Date).AddSeconds(45)
    $log="$($g.cwd)/route.log"
    do{Start-Sleep -Milliseconds 300;$rows=@(Get-Content $log -ErrorAction SilentlyContinue)}while(!$g.process.HasExited -and $rows.Count -lt 1500 -and (Get-Date) -lt $limit)
    if(!$g.process.HasExited){if($g.name -eq 'Soft'){$g.process.WaitForExit(20000) | Out-Null};if(!$g.process.HasExited){$g.process.Kill();$g.process.WaitForExit()}}
    $g.z=[double](($rows[-2]) -split ' ')[5]
}
$games | ForEach-Object {"$($_.name) $($_.api): z $($_.z)"}
foreach($g in $games){
    if($g.name -eq 'Solid' -and ($g.z -gt -3 -or $g.z -lt -7)){throw "The plants did not stop the player: $($g.api) $($g.z)"}
    if($g.name -eq 'Soft'){
        if($g.z -lt 15){throw "The player did not get through soft plants: $($g.api) $($g.z)"}
        # The saved progress has the poses: the motor turned the arm, and the rope let go of a lamp of 200 N.
        $poses=[IO.File]::ReadAllLines("$($g.cwd)/Progress.txt") | Where-Object {($_.Trim() -split ' ').Count -eq 13}
        $arm=$poses[2] -split ' ';$lamp=$poses[3] -split ' '
        if([math]::Abs([double]$arm[11]-.785) -gt .05 -and [math]::Abs([double]$arm[11]+.785) -gt .05){throw "The motor does not turn the arm: $arm"}
        if([double]$lamp[1] -gt 1){throw "The rope did not break: $lamp"}
    }
}
'Solid and soft plants, a motor and a breaking joint from AQUA to the exported game passed on Direct3D 11, Vulkan and OpenGL'
