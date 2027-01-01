# Compare the current implementation with the surf setting off and on.
# Build the WaterBench CMake target in build/engine before running this file.
param([switch]$Breakers,[int]$Width=1920,[int]$Height=1080,[string]$Api='d3d12')
$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $out="build/water-runs/$Api-$Width-$Height-$(Get-Date -Format yyyyMMdd-HHmmss)"
    New-Item $out -ItemType Directory | Out-Null
    Copy-Item Projects/Water "$out/Control" -Recurse
    $views='Beach,Ocean'
    if($Breakers){
        $views='Beach,Ocean,Lip,Cove'
        foreach($file in 'Ocean','Cove'){
            $level="$out/Control/Levels/$file.level"
            $text=Get-Content $level -Raw
            if(!$text.Contains(' spectrum ')){throw 'Missing spectrum control'}
            ($text -replace ' (spectrum|curl|spray|detect) [0-9.]+',' $1 0') | Set-Content $level -Encoding ascii
        }
    }else{
    $level="$out/Control/Levels/Ocean.level"
    $text=Get-Content $level -Raw
    if(!$text.Contains(' surf 1 ')){throw 'Missing surf control'}
    $text.Replace(' surf 1 ',' surf 0 ') | Set-Content $level -Encoding ascii
    }
    foreach($run in 'B1','N1','N2','B2'){
        $set=$run.Substring(0,1)
        $homeDir=if($set -eq 'B'){"$out/Control"}else{'Projects/Water'}
        & build/engine/Runtime/WaterBench.exe $Api Runtime/shaders $homeDir $out bench $views $set $Width $Height | Tee-Object "$out/$run.txt"
        if($LASTEXITCODE){throw "Benchmark failed on $run"}
    }
    foreach($set in 'B','N'){
        $homeDir=if($set -eq 'B'){"$out/Control"}else{'Projects/Water'}
        & build/engine/Runtime/WaterBench.exe $Api Runtime/shaders $homeDir $out shots $views $set 1280 720
        if($LASTEXITCODE){throw "Capture failed on $set"}
    }
    "Saved $out"
} finally {Pop-Location}
