# Requires a RidgeBench run. Exercise the Studio brush, undo, redo and level save in a disposable copy.
param([string]$InputFolder="build/ridge/test")
. "$PSScriptRoot/Testing.ps1"
New-Home $root
Copy-Item "$InputFolder/Stone.vpaint" $root
$level=[IO.File]::ReadAllText((Resolve-Path "$InputFolder/PaintBefore.level"))
$level=([regex]::new('"Box" "Stone.vpaint"')).Replace($level,'"Sample" "Stone.vpaint"',1)
[IO.File]::WriteAllText("$root/Check.level",$level)
Invoke-Aqua stroke '--open Check.level' -Commands 'select Sample','focus' -Clicks 'tools|terrain|vertex paint|slide:view|Undo|Redo|Save' -Frame 115
if(!(Select-String "$root/Check.level" -Pattern 'Sample" ".*Stroke-.*vpaint')){throw 'No painted mesh after redo'}
if(!(Test-Path "$root/Content/Painted/Stroke-*.vpaint")){throw 'Missing paint snapshot'}
Invoke-Aqua reload '--open Check.level' -Commands 'select Sample','focus' -Frame 65
if(Select-String "$root/Studio.log" -Pattern ' error '){throw 'Error reopening painted mesh'}
'Paint stroke saved and reopened'
