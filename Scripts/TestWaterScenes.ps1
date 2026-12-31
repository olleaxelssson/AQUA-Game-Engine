# Check the playable levels in Studio, then export a fresh copy with Ocean as its startup level.
. "$PSScriptRoot/Testing.ps1"
$limit=180
foreach($level in 'River','Lake','Cove','Beach','Depth steps','Ocean'){
    Invoke-Aqua $level -Game "$EngineRoot/Projects/Water" -Level $level -Commands 'play','step 60' -Frame 110
    $log="$root/$level/Studio.log"
    if((Select-String -Path $log -Pattern " error ") -or !(Select-String -Path $log -SimpleMatch '> step 60')){throw "Failed to play $level"}
    Select-String -Path $log -SimpleMatch 'components run'
}
$null=Invoke-Build "$root/Ocean/Game" "$root/Export" ''
foreach($api in 'd3d11','d3d12','vk','gl'){
    Wait-Runs (Start-Game "surf-$api" "$root/Export/Ocean.exe" -Frame 90 -Api $api)
    "Ocean export passed on $api"
}

