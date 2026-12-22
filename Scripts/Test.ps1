$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference = 'Stop'
Push-Location $EngineRoot
try {
    $dir = 'build/cmake/bgfx'
    foreach ($test in 'Run','Lighting') {
        $program = @{Run='example-01-cubes';Lighting='example-18-ibl'}[$test]
        $name = 'check-' + [guid]::NewGuid().ToString('N')
        $process = Start-Process "$dir/$program.exe" -WorkingDirectory $dir -ArgumentList "--d3d11 --screenshot $name" -WindowStyle Hidden -PassThru
        $null = $process.Handle # Keeps the exit code.
        if (!$process.WaitForExit(30000) -or $process.ExitCode -ne 0) { throw "$test failed or timed out" }
        $file = Join-Path $dir "$name.tga"
        $data = [IO.File]::ReadAllBytes((Resolve-Path $file).Path)
        $width = [BitConverter]::ToUInt16($data,12)
        $height = [BitConverter]::ToUInt16($data,14)
        if ($data[2] -ne 2 -or $data[16] -ne 32 -or $data.Length -lt (18+4*$width*$height)) { throw "Invalid frame" }
        $colors = [Collections.Generic.HashSet[int]]::new()
        for ($i=18; $i -lt $data.Length-3; $i+=1004) { [void]$colors.Add([BitConverter]::ToInt32($data,$i)) }
        if ($colors.Count -lt 100) { throw "Insufficient color variation" }
        if ($test -eq 'Run') {
            # Check the inset for the background color from TinyRenderer's framebuffer.
            $hits = 0
            for ($i=18; $i -lt $data.Length-3; $i+=404) {
                if ($data[$i] -eq 177 -and $data[$i+1] -eq 195 -and $data[$i+2] -eq 209) { $hits++ }
            }
            if ($hits -lt 100) { throw "TinyRenderer image missing" }
        }
        Remove-Item -LiteralPath $file
        Write-Output "$test passed ($width x $height)"
    }
} finally { Pop-Location }
