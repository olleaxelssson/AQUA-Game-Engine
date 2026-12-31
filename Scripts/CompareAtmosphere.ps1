# Supply a WaterBench with the same camera fixture linked against the previous runtime.
param([string]$Before='build/atmo/old.exe',[string]$OldShaders='build/atmo/old',
      [string]$After='build/engine/Runtime/WaterBench.exe',[string]$Output='build/atmo/results',
      [string]$Api='d3d11',[switch]$Walk,[switch]$Stills)
$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    foreach($path in $Before,$After,$OldShaders){if(!(Test-Path $path)){throw "Missing $path"}}
    # Reuse the fixed River camera in both runners. The level is the Sun hall fixture.
    $hall="$Output/Hall"
    New-Item "$hall/Levels" -ItemType Directory -Force | Out-Null
    $assets=(Resolve-Path Projects/Surfaces/Assets).Path.Replace('\','/')
    $level=[IO.File]::ReadAllText((Resolve-Path 'Projects/Surfaces/Levels/Sun hall.level'))
    [IO.File]::WriteAllText("$((Resolve-Path $hall).Path)/Levels/River.level",$level.Replace('../Assets/',"$assets/"))
    $runs=if($Walk -or $Stills){'A','B'}else{'A','B','A1','B1','B2','A2'}
    foreach($run in $runs){
        $id=$run.Substring(0,1)
        $exe=$After
        $shaders='Runtime/shaders'
        if($id -eq 'A'){$exe=$Before;$shaders=$OldShaders}
        $mode=if($Walk){'walk'}elseif($run.Length -eq 1){'shots'}else{'bench'}
        $w,$h=if($Walk){800,450}else{1920,1080}
        # Save the second still after the natural lighting worker has had a second warmup.
        $sets=if($mode -eq 'shots'){"$id$id"}else{$id}
        if(!$Walk){
            & $exe $Api $shaders Projects/Surfaces $Output $mode all $sets $w $h atmosphere | Tee-Object "$Output/$run.txt"
            if($LASTEXITCODE){throw "Surfaces failed at $run"}
        }
        & $exe $Api $shaders $hall $Output $mode River $sets $w $h | Tee-Object "$Output/$run-hall.txt"
        if($LASTEXITCODE){throw "Sun hall failed at $run"}
        if($mode -eq 'shots'){Move-Item "$Output/River-$id.png" "$Output/Hall-$id.png" -Force}
    }
} finally {Pop-Location}
