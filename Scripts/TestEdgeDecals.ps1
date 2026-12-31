# EdgeBench creates the rigid test mesh, then Studio adds and serializes the strips.
. "$PSScriptRoot/Testing.ps1"
$limit=120
$bench="$EngineRoot/build/engine/Runtime/EdgeBench.exe"
if(!(Test-Path $bench)){throw "Build EdgeBench in build/engine first"}
& $bench d3d11 "$EngineRoot/Runtime/shaders" "$root/fixture"
if($LASTEXITCODE){throw 'EdgeBench failed'}
New-Home $root
Copy-Item "$root/fixture/Before.level" "$root/Corner.level"
Invoke-Aqua generate '--open Corner.level' -Commands 'select Cabinet','edgedecals 0.06 45 0.1','undo','save' -Then @(45,@('redo','save')) -Frame 90
if((Select-String "$root/Corner.level" -Pattern ' Decal .*edge 1').Count -ne 12){throw 'Expected twelve saved edge strips'}
Invoke-Aqua reopen '--open Corner.level' -Commands 'select Cabinet','focus','play','step 30' -Frame 75
if(Select-String "$root/Studio.log" -Pattern ' error '){throw 'Error reopening edge decals'}
'Studio edge generation, undo/redo and reload passed'
Copy-Item "$root/fixture/Before.level" "$root/Inspector.level"
Invoke-Aqua menu '--open Inspector.level' -Commands 'select Cabinet','focus' -Clicks 'material menu|edge menu|create edge decals|Save' -Frame 95
if((Select-String "$root/Inspector.level" -Pattern ' Decal .*edge 1').Count -ne 12){throw 'Inspector did not create twelve edge strips'}
if((Select-String "$root/Inspector.level" -Pattern ' Decal .*damage .*parallax .*rounding ').Count -ne 12){throw 'Missing edge relief controls'}
Invoke-Aqua update '--open Inspector.level' -Commands 'select Cabinet','focus' -Clicks 'material menu|edge menu|stone wear|create edge decals|Save' -Frame 95
if((Select-String "$root/Inspector.level" -Pattern ' Decal .*edge 1').Count -ne 12){throw 'Updating relief duplicated edge strips'}
if((Select-String "$root/Inspector.level" -Pattern ' Decal .*spall 1').Count -ne 12){throw 'Stone profile was not saved'}
'Material menu created and updated twelve edge decals'
Invoke-Aqua packer '--open Inspector.level' -Clicks 'tools|channel packer' -Frame 80
'Opened the channel packer from Tools'
Copy-Item "$root/fixture/Before.level" "$root/Bevel.level"
Invoke-Aqua bevel '--open Bevel.level' -Commands 'select Cabinet','focus' -Clicks 'material menu|edge menu|bake bevel|create edge decals|Save' -Frame 105
if(!(Select-String "$root/Bevel.level" -Pattern 'Bevel-.*vpaint') -or (Select-String "$root/Bevel.level" -Pattern ' Decal .*edge 1').Count -ne 12){throw 'Expected baked mesh and twelve edge strips'}
Invoke-Aqua rounded '--open Bevel.level' -Commands 'select Cabinet','focus' -Frame 70
if(Select-String "$root/Studio.log" -Pattern ' error '){throw 'Error reopening bevel'}
'Baked and reopened a weighted bevel with twelve strips'
Copy-Item "$root/fixture/Before.level" "$root/Fracture.level"
Invoke-Aqua fracture '--open Fracture.level' -Commands 'select Cabinet','focus' -Clicks 'material menu|edge menu|stone wear|bake chunks|create edge decals|Save' -Frame 125
if(!(Select-String "$root/Fracture.level" -Pattern 'Fracture-.*vpaint') -or (Select-String "$root/Fracture.level" -Pattern ' Decal .*edge 1').Count -ne 12){throw 'Expected displaced mesh with twelve wear strips'}
Invoke-Aqua fractured '--open Fracture.level' -Commands 'select Cabinet','focus' -Frame 70
if(Select-String "$root/Studio.log" -Pattern ' error '){throw 'Error reopening displaced mesh'}
'Baked and reopened structural edge damage'
