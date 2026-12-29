# Uses the editor window as a person does: renames in the list, selects with a box, walks through the history, changes a key,
# keeps a workspace, marks a folder, finds a setting and an object, and adds the ready-made game screens.
param([switch]$Keep) # Leaves the pictures.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Ground '0 -0.5 0' '40 1 40' 1)
function Start-Edit($run,$commands,$clicks){Start-Aqua $run -Game "$root/Game" -Commands $commands -Clicks $clicks}
function Get-Names($run){Get-Content "$root/$run/Game/Levels/Room.level" | Where-Object {$_ -match '^"[^"]*" "(@|")'} | ForEach-Object {($_ -split '"')[1]}}
$three='goto 0 .5 0','spawn box','goto 2 .5 0','spawn sphere','goto -2 .5 0','spawn cone'
$screens='Main menu','Pause menu','Health and score','You win'
$add=($screens | ForEach-Object {"right:below the rows|Game screen|+ $_|-"}) -join '|'
Wait-Runs @((Start-Edit rename $three 'right:row:1|rename object|-|type:Crate|row:2|Save|-|-'),
    (Start-Edit box ($three+'select Ground') 'box:290,140,965,428|-|key:shift+H|-|key:shift+H|key:ctrl+G|-|Save|-|-'),
    (Start-Edit history $three 'window|open history|-|-|step 2|-|step 0|step 1|-|Save|-|-'),
    (Start-Edit screens 'goto 0 1 0' "$add|Save|-|-"))
New-Home "$root/find" # The search also reads the guides.
New-Item "$root/find/Docs" -ItemType Directory | Out-Null
Copy-Item "$EngineRoot/Docs/*.md" "$root/find/Docs"
Wait-Runs @((Start-Edit keys ($three+'theme 3','accent 2') 'window|open keys|-|key focus|key:shift+G|-|key clone|key:shift+G|-|-|window|workspace name|type:Mine|-|-'),
    (Start-Edit find ($three+'view_cube 1','notices 1') 'commands|-|type:cone|-|find setting|type:friction|-|favorites|mark folder|-|cube +X|-|-|-|Save|-|-'),
    (Start-Edit menu ($three+'theme 3') 'right:view|-|view Clone|-|right:view|-|+ Group|-|Save|-|-'),
    (Start-Edit shape ($three+'screen_shape 6','theme 1','accent 4','log hello','log hello') 'right:row:1|show only|-|panel Console|-|log search|type:hello|-|-'))
foreach($want in @('rename','^Ground Crate Sphere Cone$'),@('box','Box Sphere Cone'),@('box','Group'),@('history','^Ground Box$'),@('menu','^Ground Box Sphere Cone Cone copy Group$')){
    $names="$(Get-Names $want[0])"
    if($names -notmatch $want[1]){throw "$($want[0]) left: $names"}
}
$grouped=@(Get-Content "$root/box/Game/Levels/Room.level" | Where-Object {$_ -match '^"(Box|Sphere|Cone)" ' -and ($_ -split '"')[6].Trim().Split(' ')[20] -ne '-1'}).Count
if($grouped -ne 3){throw "$grouped of the 3 objects are in the group"}
$made=@(Get-Names screens)
foreach($name in $screens){if($made -notcontains $name){throw "No $name"}}
if(@($made -eq 'Settings screen').Count -ne 1){throw 'The menus do not share the settings'}
$keys=Get-Content "$root/keys/Studio.keys"
if("$keys" -ne 'focus none clone Shift+G'){throw "Keys: $keys"}
Assert-File "$root/keys/Studio.workspaces/Mine.ini" '\Atools[^\n]*\n\s*\['
Assert-File "$root/find/Studio.log" $null '\berror\b.*'
if($Keep){(Get-ChildItem "$root/*/*.tga").FullName}
'Names, the box, the history, keys, a workspace, the search and five game screens passed'
if(!$Keep){Remove-Item $root -Recurse -Force}
