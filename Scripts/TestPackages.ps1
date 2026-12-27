# Moves a door with a model, two pictures and a script from one project to an empty one, with the mouse. Then a new version, and removal.
. "$PSScriptRoot/Testing.ps1"
$one="$root/One";$two="$root/Two"
$picture={param($file,$red) Add-Type -AssemblyName System.Drawing;$b=New-Object Drawing.Bitmap 8,8;foreach($x in 0..7){foreach($y in 0..7){$b.SetPixel($x,$y,[Drawing.Color]::FromArgb($red,40,40))}};$b.Save($file);$b.Dispose()}
Write-Game $one (Format-Object Floor '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0 -6' -Visible 0),
    (Format-Object Door '0 1 0' '1 1 1' 1 -Model '../Assets/Models/door.obj' -Texture '../Assets/Textures/wood.png') 'COMPONENTS 1','2 BobbingComponent 0'
Write-Game $two (Format-Object Floor '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0 -6' -Visible 0)
New-Item -ItemType Directory -Force "$one/Assets/Models","$one/Assets/Textures" | Out-Null
Copy-Item "$EngineRoot/Runtime/assets/crystal.obj" "$one/Assets/Models/door.obj"
& $picture "$one/Assets/Textures/wood.png" 200;& $picture "$one/Assets/Textures/lock.png" 100
$homes='make','new','update','leave'
function Set-Scripts($run,$with){
    New-Item -ItemType Directory -Force "$root/$run/GameScripts" | Out-Null
    if($with){Copy-Item "$EngineRoot/GameScripts/BobbingComponent.cpp" "$root/$run/GameScripts"}
}
New-Home "$root/make";Set-Scripts make $true
Invoke-Aqua make -Game $one -Commands 'select Door' -Clicks 'tools|packages|packages Make one|package selection|pick Assets/Textures/lock.png|package name|ctrl:package name|type:Oak Door|package to shelf'
$pack="$root/make/Packages/oak-door.aqua-pack"
if(!(Test-Path $pack)){throw 'No package was made'}
# Into an empty project. Without trust nothing goes in, as it has a script.
foreach($run in 'new','refused'){New-Home "$root/$run";Set-Scripts $run $false}
Wait-Runs @((Start-Aqua new -Game $two -Commands "package $pack" -Clicks 'package file BobbingComponent.cpp|trust package|package take'),
    (Start-Aqua refused -Game $two -Commands "package $pack" -Clicks 'package take'))
if(Test-Path "$root/refused/Game/Assets"){throw 'A package with a script went in without trust'}
$files='Assets/Prefabs/Door.prefab','Assets/Models/door.obj','Assets/Textures/wood.png','Assets/Textures/lock.png'
foreach($f in $files){if(!(Test-Path "$root/new/Game/$f")){throw "Missing $f"}}
if((Get-FileHash "$root/new/GameScripts/BobbingComponent.cpp").Hash -ne (Get-FileHash "$EngineRoot/GameScripts/BobbingComponent.cpp").Hash){throw 'The script did not come along'}
Assert-File "$root/new/Game/Packages/oak-door.package" '^PACKAGE1 1$'
# Version 2 has another wood. The user of the other project changed the lock.
& $picture "$root/make/Game/Assets/Textures/wood.png" 60;& $picture "$root/make/Game/Assets/Textures/lock.png" 61
Remove-Item "$root/make/make.*"
$shelf="$root/again";New-Home $shelf;Set-Scripts again $true
New-Item -ItemType Directory "$shelf/Packages" | Out-Null;Copy-Item $pack "$shelf/Packages"
Invoke-Aqua again -Game "$root/make/Game" -Clicks 'tools|packages|packages Shelf|next version Oak Door|package to shelf'
New-Home "$root/update";Copy-Item "$root/new/GameScripts" "$root/update" -Recurse
& $picture "$root/new/Game/Assets/Textures/lock.png" 5
$mine=(Get-FileHash "$root/new/Game/Assets/Textures/lock.png").Hash
Invoke-Aqua update -Game "$root/new/Game" -Commands "package $shelf/Packages/oak-door.aqua-pack" -Clicks 'package take'
$new="$root/update/Game"
Assert-File "$new/Packages/oak-door.package" '^PACKAGE1 2$'
if((Get-FileHash "$new/Assets/Textures/wood.png").Hash -ne (Get-FileHash "$root/make/Game/Assets/Textures/wood.png").Hash){throw 'The picture is still the old one'}
if((Get-FileHash "$new/Assets/Textures/lock.png").Hash -ne $mine){throw 'The update changed a file of the user'}
# The door is in a level and in the game. Then the package goes away.
New-Home "$root/use" -Export;Copy-Item "$root/new/GameScripts" "$root/use" -Recurse
New-Home "$root/leave";Copy-Item "$root/new/GameScripts" "$root/leave" -Recurse
Wait-Runs @((Start-Aqua use -Game $new -Commands 'spawn Assets/Prefabs/Door.prefab','save',"export $root/Out"),
    (Start-Aqua leave -Game $new -Clicks 'tools|packages|remove package Oak Door|remove package now'))
$left=Get-ChildItem "$root/leave/Game/Assets" -Recurse -File | ForEach-Object Name
if("$left" -ne 'lock.png lock.png.meta' -and "$left" -ne 'lock.png'){throw "Left behind: $left"}
if((Test-Path "$root/leave/Game/Packages") -or (Get-ChildItem "$root/leave/GameScripts")){throw 'The list or the script is left behind'}
foreach($run in 'make','new','again','update','leave'){Assert-File "$root/$run/Studio.log" $null ' error .*',' warning .*not run'}
Wait-Runs @(foreach($frame in 5,40){Start-Game "door-$frame" "$root/Out/Room.exe" -Frame $frame})
$moved=[Picture]::Changed("$root/door-5/picture.tga","$root/door-40/picture.tga",300,980,100,600)
"The door with its script changes $moved pixels in the game"
if($moved -lt 300){throw 'The script does not move the door'}
'Package checks passed: made, let in, trust, update, own changes, removal, export'
