# The window Timeline: bars for the threads, a frame that the mouse chooses, the saved file, and the list of memory.
. "$PSScriptRoot/Testing.ps1"
New-Home $root
Wait-Runs @((Start-Aqua timeline -Commands 'timeline' -Then 150,'memory 5' -Clicks '-|-|-|-|-|-|-|-|-|-|timeline frames|timeline save'),
    (Start-Aqua memory -Commands 'timeline' -Then 150,'memory 5' -Clicks '-|-|timeline Memory' -Frame 170))
$bars=(Read-Text "$root/timeline.json" | ConvertFrom-Json).traceEvents
$frames=@($bars | Where-Object {$_.ph -eq 'X' -and $_.name -like 'Frame *'}).Count
$names=$bars.name | Sort-Object -Unique
foreach($name in 'Frame','Render frame','Panels'){if($names -notcontains $name){throw "The saved timeline has no $name"}}
Assert-File "$root/Studio.log" 'All of AQUA: \d+ MB'
"Timeline checks passed: $frames frames, $(@($bars).Count) bars"
