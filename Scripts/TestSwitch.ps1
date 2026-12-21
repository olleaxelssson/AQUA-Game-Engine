$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference = 'Stop'
Push-Location "$EngineRoot/build/cmake/bgfx"
try {
    foreach ($demo in '01-cubes','18-ibl') {
        foreach ($api in 'vk','gl') {
            $file = "switched-$api.tga"
            if (Test-Path $file) { throw "Move the existing $file before testing" }
            $p = Start-Process ".\example-$demo.exe" -ArgumentList "--d3d11 --switch-test $api" -PassThru -WindowStyle Hidden
            if (!$p.WaitForExit(10000) -or $p.ExitCode -ne 0) { throw "$demo restart failed" }
            for ($i=0; $i -lt 100 -and !(Test-Path $file); $i++) { Start-Sleep -Milliseconds 100 }
            Start-Sleep -Milliseconds 250
            if ((Get-Item $file).Length -lt 1000000) { throw "$demo $api frame incomplete" }
            Move-Item -LiteralPath $file -Destination "$demo-$api.tga" -Force
            Write-Output "$demo -> $api frame saved"
        }
    }
} finally { Pop-Location }
