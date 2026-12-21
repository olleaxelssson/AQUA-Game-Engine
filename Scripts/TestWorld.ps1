$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$bin=Join-Path $EngineRoot 'build/cmake/bgfx'
$root=Join-Path $EngineRoot ('build/world-checks/'+[guid]::NewGuid().ToString('N'))
$dir=Join-Path $root 'a/b/runtime'
New-Item $dir -ItemType Directory -Force | Out-Null
foreach ($format in 'dxbc','spirv','glsl') {
    $out=New-Item "$dir/shaders/$format" -ItemType Directory -Force
    Copy-Item "$bin/shaders/$format/*_instancing.bin" $out.FullName
}
Push-Location $dir
try {
    & "$bin/WorldChecks.exe"
    if($LASTEXITCODE){throw 'Simulation checks failed'}
    # Isolate test scenes from the player's save. Use cyan paint and no shadow pass.
    Set-Content "$root/Highland.scene" 'HIGHLAND1 1.9 102 .92 .5 0 0 1 1 .09 .39 .32 .24 .255 .32' -Encoding ascii
    function Invoke-HighlandCheck($flags,$name,$cyan) {
        $p=Start-Process "$bin/Highland.exe" -WorkingDirectory $dir -ArgumentList $flags -WindowStyle Hidden -PassThru
        if(!$p.WaitForExit(20000) -or $p.ExitCode -ne 0){throw "Launch failed $flags"}
        $path="$dir/$name.tga"
        for($i=0;$i -lt 100;$i++){
            if((Test-Path $path) -and (Get-Item $path).Length -ge 3686418){break}
            Start-Sleep -Milliseconds 100
        }
        for($attempt=0;$attempt -lt 50;$attempt++){
            try { $bytes=[IO.File]::ReadAllBytes($path); break }
            catch [IO.IOException] { if($attempt -eq 49){throw}; Start-Sleep -Milliseconds 100 }
        }
        if($bytes.Length -ne 3686418 -or $bytes[2] -ne 2 -or $bytes[16] -ne 32){throw "Invalid capture $name"}
        $hits=0
        for($y=130;$y -lt 590;$y+=3){
            for($x=555;$x -lt 760;$x+=3){
                $i=18+4*($y*1280+$x)
                if($cyan){
                    if($bytes[$i] -gt 140 -and $bytes[$i+1] -gt 140 -and $bytes[$i+2] -lt 10){$hits++}
                }elseif($bytes[$i+2] -gt 145 -and $bytes[$i+1] -lt 75 -and $bytes[$i] -lt 45){$hits++}
            }
        }
        if($hits -lt 180){throw "Missing car material in $name ($hits samples)"}
        Write-Output "$name passed ($hits samples)"
    }
    foreach($api in 'd3d11','vk','gl'){
        Invoke-HighlandCheck "--$api --drive-test --screenshot-frame 385 --screenshot drive-$api" "drive-$api" $false
    }
    Invoke-HighlandCheck '--d3d11 --screenshot restored' 'restored' $true
    foreach($api in 'vk','gl'){
        Invoke-HighlandCheck "--d3d11 --switch-test $api" "switched-$api" $true
    }
    Write-Output $dir
}finally{Pop-Location}

