# Compare the current implementation with the surf setting off and on.
# Build the WaterBench CMake target in build/engine before running this file.
param([int]$Width=1920,[int]$Height=1080,[string]$Api='d3d11')
$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $out="build/water-runs/$Api-$Width-$Height-$(Get-Date -Format yyyyMMdd-HHmmss)"
    New-Item $out -ItemType Directory | Out-Null
    Copy-Item Projects/Water "$out/Control" -Recurse
    $level="$out/Control/Levels/Ocean.level"
    $text=Get-Content $level -Raw
    if(!$text.Contains(' surf 1 ')){throw 'Missing surf control'}
    $text.Replace(' surf 1 ',' surf 0 ') | Set-Content $level -Encoding ascii
    foreach($run in 'B1','N1','N2','B2'){
        $set=$run.Substring(0,1)
        $homeDir=if($set -eq 'B'){"$out/Control"}else{'Projects/Water'}
        & build/engine/Runtime/WaterBench.exe $Api Runtime/shaders $homeDir $out bench Beach,Ocean $set $Width $Height | Tee-Object "$out/$run.txt"
        if($LASTEXITCODE){throw "Benchmark failed on $run"}
    }
    foreach($set in 'B','N'){
        $homeDir=if($set -eq 'B'){"$out/Control"}else{'Projects/Water'}
        & build/engine/Runtime/WaterBench.exe $Api Runtime/shaders $homeDir $out shots Beach,Ocean $set 1280 720
        if($LASTEXITCODE){throw "Capture failed on $set"}
    }
    "Saved $out"
} finally {Pop-Location}
