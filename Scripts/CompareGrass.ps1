# Make a separate, playable Vegetation project. Use a new folder to keep previous comparisons.
param([string]$Out = 'build/grass', [switch]$Measure, [switch]$Pictures, [switch]$Reuse)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$bench = "$root/build/engine/Runtime/VegetationBench.exe"
$work = [IO.Path]::GetFullPath((Join-Path $root $Out))
$project = "$work/Vegetation"
if (!(Test-Path $bench)) { throw 'Build the VegetationBench target in build/engine first.' }
if ($env:GRASS -or $env:PASSES) { throw 'Clear GRASS and PASSES for the default benchmark.' }
function Invoke-GrassBench {
    & $bench @args
    if ($LASTEXITCODE) { throw "VegetationBench failed with exit code $LASTEXITCODE" }
}
if (!$Reuse) {
    if (Test-Path $project) { throw "Choose a new -Out folder or use -Reuse for $project" }
    New-Item -ItemType Directory -Force $work | Out-Null
    Copy-Item "$root/Projects/Vegetation" $project -Recurse
    & python -B "$root/Scripts/MakeGrass.py" "$project/Assets"
    if ($LASTEXITCODE) { throw 'Could not make the grass assets.' }
    Invoke-GrassBench variants $project
    $start = Get-Content "$project/Vegetation.aqua-proj" -Raw
    [IO.File]::WriteAllText("$project/Vegetation.aqua-proj", $start.Replace('Woodland trail.level', 'Woodland trail - 15 - Geometry.level'))
}
Push-Location $work
try {
    $base = 'd3d12', "$root/Runtime/shaders", $project, '.'
    if ($Measure) {
        foreach ($order in 'DEFGHI','IHGFED') {
            Invoke-GrassBench @base timing walk 'trail,edge,wet' $order 1920 1080 |
                Tee-Object -FilePath "$work/$order.txt"
        }
        Invoke-GrassBench @base timing counts 'trail,edge,wet' DEFGHI 1920 1080 |
            Tee-Object -FilePath "$work/counts.txt"
    }
    if ($Pictures) {
        Invoke-GrassBench @base checks check all GHI 1280 720 | Tee-Object -FilePath "$work/bend.txt"
        Invoke-GrassBench @base still shots 'middle,far,reed' DEF 1920 1080
        Invoke-GrassBench @base still shots 'edge,meadowLow,trail,wet,feet' DEFGHI 1920 1080
        Invoke-GrassBench @base motion motion 'feet,edge' GHI 1280 720
        Invoke-GrassBench @base control motion feet I 1280 720 contactgrass
    }
} finally {
    Pop-Location
}
