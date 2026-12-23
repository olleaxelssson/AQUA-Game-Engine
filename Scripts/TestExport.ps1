# Exports a level with Studio, moves the result to a folder with an unusual name, and plays it there on each graphics API.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime","$root/mine" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
Set-Content "$root/mine/diary.txt" 'Keep me'
# Studio looks for the built player and the licenses in its own folder.
New-Item "$root/build/cmake/bgfx" -ItemType Directory | Out-Null
Copy-Item "$EngineRoot/build/cmake/bgfx/Player.exe","$EngineRoot/build/cmake/bgfx/redist" "$root/build/cmake/bgfx" -Recurse
foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
    $to=$root+$license.FullName.Substring($EngineRoot.Length)
    New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
    Copy-Item $license.FullName $to
}
$name='Test Game'
$away=Join-Path $env:TEMP ("engine export $([char]0x044F)$([char]0x6728) $PID")
Write-Output $root
try{
    function Invoke-Studio($run,$text){
        Set-Content "$root/$run.txt" $text -Encoding ascii
        $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --screenshot $run --screenshot-frame 60 --run $run.txt"
        if(!$p.WaitForExit(40000) -or $p.ExitCode){throw "Studio failed: $run"}
    }
    # A script and a moving object in the level, a marked start, and the export twice: the second replaces the first.
    Invoke-Studio 'prepare' "select plinth`ncomponent BobbingComponent height 0.2`nsound Runtime/assets/chime.mp3 play 1 0 1`ngoto 3 1 -4`nspawn box`nsave"
    $level=[IO.File]::ReadAllText("$root/Studio.level")
    $at=$level.LastIndexOf('"Box')
    if($at -lt 0){throw 'No box in the level'}
    [IO.File]::WriteAllText("$root/Studio.level",$level.Substring(0,$at)+'"Player start"'+$level.Substring($level.IndexOf('"',$at+1)+1))
    Invoke-Studio 'export' "export `"out/$name`" `"$name`"`nexport `"out/$name`" `"$name`""
    if(!(Select-String -Quiet -SimpleMatch 'Exported' "$root/Studio.log")){throw "Nothing exported: $(Get-Content "$root/Studio.log" -Tail 5)"}
    Invoke-Studio 'refuse' "export mine `"$name`""
    if(!(Select-String -Quiet -SimpleMatch 'has other files in it' "$root/Studio.log")){throw 'Exported over a folder with other files'}
    if((Get-Content "$root/mine/diary.txt") -ne 'Keep me' -or @(Get-ChildItem "$root/mine").Count -ne 1){throw 'Export changed another folder'}
    & "$PSScriptRoot/Unpack.ps1" "$root/out/$name/data.pack" "$root/unpacked"
    $made=Get-ChildItem "$root/out/$name","$root/unpacked" -Recurse -File
    foreach($need in "$name.exe",'Licenses.txt','game.level','game.txt','chime.mp3','vcruntime140.dll','msvcp140.dll'){if($made.Name -notcontains $need){throw "The game has no $need"}}
    if(Test-Path "$root/out/$name/data*" -Exclude data.pack){throw 'The export left its working folder'}
    if(Select-String -Quiet ':[/\\]' "$root/unpacked/game.level"){throw 'The level names a folder of this computer'}
    Move-Item "$root/out/$name" $away
    $runs=foreach($api in 'd3d11','vk','gl'){
        $cwd=New-Item "$root/$api" -ItemType Directory
        $p=Start-Process "$away/$name.exe" "--$api --ui-test --screenshot $api --screenshot-frame 140" -WorkingDirectory $cwd -WindowStyle Hidden -PassThru
        $null=$p.Handle # Keeps the exit code readable.
        @{api=$api;process=$p;cwd=$cwd}
    }
    $dll=$null
    for($i=0;$i -lt 60 -and !$dll -and !$runs[0].process.HasExited;$i++){
        Start-Sleep -Milliseconds 50
        $dll=(Get-Process -Id $runs[0].process.Id).Modules | Where-Object ModuleName -eq 'vcruntime140.dll' | Select-Object -First 1
    }
    if(!$dll -or $dll.FileName -notlike '*engine export*'){throw "The game does not use its own C++ runtime, but: $($dll.FileName)"}
    "C++ runtime: $($dll.FileName)"
    foreach($r in $runs){
        $api=$r.api
        if(!$r.process.WaitForExit(40000)){$r.process.Kill();throw "$api did not finish"}
        if($r.process.ExitCode){throw "$api failed: $(Get-Content "$($r.cwd)/player-error.txt" -ErrorAction SilentlyContinue)"}
        $colors=[IO.File]::ReadAllBytes("$($r.cwd)/$api.tga") | Select-Object -Skip 2000 -First 400000 | Group-Object -NoElement
        if($colors.Count -lt 60){throw "$api picture is blank"}
        # Frame, feet, on the ground, components that run, menu, sounds that play.
        $rows=Get-Content "$($r.cwd)/player.log" | ForEach-Object {,($_ -split ' ')}
        $from=$rows[0]; $to=$rows[1]
        if([math]::Abs([double]$from[1]-3) -gt .1 -or [math]::Abs([double]$from[3]+4) -gt .1){throw "$api starts at $from"}
        $walked=[math]::Sqrt([math]::Pow([double]$to[1]-[double]$from[1],2)+[math]::Pow([double]$to[3]-[double]$from[3],2))
        if($walked -lt 1.5 -or $walked -gt 4 -or [double]$to[3]-[double]$from[3] -lt $walked*.95){throw "$api walked $walked m, from $from to $to"}
        if($to[7] -ne '1'){throw "$api plays no sound: $to"}
        if($from[4] -ne '1' -or $from[5] -ne '1'){throw "$api is not on the ground, or its script does not run: $from"}
    }
}finally{
    if(Test-Path $away){Remove-Item -LiteralPath $away -Recurse -Force}
}
'Export from Studio, replace an export, refuse a folder in use, own C++ runtime, folder with another alphabet, start point, walking, a script and a sound passed on Direct3D 11, Vulkan and OpenGL'
