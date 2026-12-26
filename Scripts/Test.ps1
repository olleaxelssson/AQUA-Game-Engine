# The two demo programs draw a picture with many colors, and the one of TinyRenderer is in the first.
. "$PSScriptRoot/Testing.ps1"
$limit=30
$dir="$EngineRoot/build/cmake/bgfx"
foreach($test in @('Run','01-cubes'),@('Lighting','18-ibl')){
    $name,$program=$test
    $file="$root/$name.tga"
    Wait-Runs (Start-Run $name "$dir/example-$program.exe" $dir "--d3d11 --screenshot `"$root/$name`"" '' $file)
    $picture=[Picture]::new($file)
    $data=[IO.File]::ReadAllBytes($file)
    if($data[16] -ne 32){throw 'Invalid frame'}
    $colors=[Collections.Generic.HashSet[int]]::new()
    for($i=18;$i -lt $data.Length-3;$i+=1004){[void]$colors.Add([BitConverter]::ToInt32($data,$i))}
    if($colors.Count -lt 100){throw 'Insufficient color variation'}
    if($name -eq 'Run'){
        # The background color of TinyRenderer's framebuffer in the inset.
        $hits=0
        for($i=18;$i -lt $data.Length-3;$i+=404){if($data[$i] -eq 177 -and $data[$i+1] -eq 195 -and $data[$i+2] -eq 209){$hits++}}
        if($hits -lt 100){throw 'TinyRenderer image missing'}
    }
    "$name passed ($($picture.Width) x $($picture.Height))"
}
