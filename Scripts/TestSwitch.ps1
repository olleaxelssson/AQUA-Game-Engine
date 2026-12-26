# The demo programs start again with another graphics API, and draw a picture there.
. "$PSScriptRoot/Testing.ps1"
$limit=10
$dir="$EngineRoot/build/cmake/bgfx"
foreach($demo in '01-cubes','18-ibl'){
    foreach($api in 'vk','gl'){
        $file="$dir/switched-$api.tga"
        if(Test-Path $file){throw "Move the existing $file before testing"}
        Wait-Runs (Start-Run "$demo to $api" "$dir/example-$demo.exe" $dir "--d3d11 --switch-test $api")
        for($i=0;$i -lt 100 -and !(Test-Path $file);$i++){Start-Sleep -Milliseconds 100}
        Start-Sleep -Milliseconds 250
        if((Get-Item $file).Length -lt 1000000){throw "$demo $api frame incomplete"}
        Move-Item $file "$root/$demo-$api.tga"
        "$demo -> $api frame saved"
    }
}
