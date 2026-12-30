# Run after BuildStudio and the VegetationBench build. Keep the example project untouched.
. "$PSScriptRoot/Testing.ps1"
& "$PSScriptRoot/CompareGrass.ps1" -Out 'build/studio-checks/TestGrass/source' > "$root/generate.log"
$project = "$root/source/Vegetation"
foreach ($case in 'Woodland trail - 15 - Geometry', 'Wetland road - 15 - Hybrid') {
    $name = $case.Split(' ')[0]
    $run = Start-Aqua $name -Game $project -Level $case -Commands 'big_view 1','play' -Frame 180
    Wait-Runs $run
    Assert-File "$root/$name/Game/Levels/$case.level" @('^LIVELY 1$', '^COVER (22|27)$', '"trampled clover grass"')
}
'Grass comparisons opened in Play'
