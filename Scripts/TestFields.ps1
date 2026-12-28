# The Inspector shows where the selected objects differ, gives them all one value, and sets one value back to the default or to the
# prefab, copies it and pastes it. Arrange lines up their sides. A number field also takes a sum. The Move tool puts a corner on another corner. The command line offers what can follow.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
Write-Game $game (Format-Object Small '0 1 0' -Body 2 -Mass 2),(Format-Object Big '3 1 0' '2 2 2' -Body 2 -Mass 5),(Format-Object 'Far box' '-4 1 3')
$room=@{Game=$game}
$prefabs=@{Game="$EngineRoot/Projects/Examples";Level='Prefabs'}
$line='developer|open command line|command line'
Wait-Runs @(
    Start-Aqua differ @room -Clicks 'row:0|ctrl:row:1|body'
    Start-Aqua typed @room -Clicks 'row:0|ctrl:row:1|body|ctrl:mass|type:(2+0.5)*2|Save'
    Start-Aqua both @room -Clicks 'row:0|ctrl:row:1|body|right:mass|field default|Save'
    Start-Aqua pasted @room -Clicks 'row:0|body|right:friction|field copy|right:mass|field paste|Save'
    Start-Aqua refused @room -Clicks 'row:0|body|right:mass|field copy|right:layer|field paste|right:friction|field paste|Save'
    Start-Aqua moved @prefabs -Clicks 'row:4|slide:value y|Save'
    Start-Aqua reset @prefabs -Clicks 'row:4|slide:value y|right:value y|field prefab|Save'
    Start-Aqua undone @prefabs -Clicks 'row:4|slide:value y|right:value y|field prefab|Undo|Save'
    Start-Aqua looks @room -Clicks 'rendering|ctrl:exposure|type:3|ctrl:bloom|type:0.5|Save'
    Start-Aqua lookBack @room -Clicks 'rendering|ctrl:exposure|type:3|right:exposure|field copy|right:bloom|field paste|right:exposure|field default|Save'
    Start-Aqua lookUndone @room -Clicks 'rendering|ctrl:exposure|type:3|right:exposure|field default|Undo|Save'
    Start-Aqua warm @room -Clicks 'lighting|right:sun color|field warmth|Light bulb|Save'
    Start-Aqua matching @room -Clicks 'lighting|right:sun color|field warmth|Light bulb|right:sun color|field matching|Opposite|Save'
    Start-Aqua white @room -Commands 'white #d8c09a' -Clicks 'Save'
    Start-Aqua sky @room -Clicks 'lighting|real sky|Save'
    Start-Aqua corner @room -Clicks 'row:0|Move|corner:corner Small>corner Big|Save'
    Start-Aqua low @room -Clicks 'row:0|ctrl:row:1|ctrl:row:2|arrange|low Y|Save|Save'
    Start-Aqua high @room -Clicks 'row:0|ctrl:row:1|ctrl:row:2|arrange|high Y|Save|Save'
    Start-Aqua gaps @room -Clicks 'row:0|ctrl:row:1|ctrl:row:2|arrange|gaps X|Save|Save'
    Start-Aqua tips @room -Clicks "$line|text:paren|tip parent|text:Bi|tip Big|type:|Save" -Commands 'select "Far box"'
    Start-Aqua begun @room -Clicks "$line|type:help|text:select Big|key:Down|key:Up|key:Down|type:|type:delete|Save"
    Start-Aqua tab @room -Clicks "$line|text:select far|key:Tab|type:|type:delete|Save"
)
function Get-Object($run,$name){ # Its numbers in the file: place, turn, size, color, metal, roughness, body, mass, friction, bounce, visible, shadow, parent.
    if((Read-Text "$root/$run/Game/Levels/Room.level") -notmatch "(?m)^`"$name`" `"[^`"]*`" `"[^`"]*`" ([^`"]*)"){throw "No $name in $run"}
    [double[]]($Matches[1].Trim() -split ' ')
}
function Assert-Mass($run,$small,$big){
    $have=(Get-Object $run Small)[15],(Get-Object $run Big)[15]
    if("$have" -ne "$small $big"){throw "Masses in ${run}: $have"}
}
Assert-Mass typed 5 5
Assert-Mass both 1 1
Assert-Mass pasted 0.5 5
if((Get-Object refused Small)[16] -ne 2){throw 'The mass did not go to the friction'}
$y=foreach($run in 'moved','reset','undone'){[double][regex]::Match((Read-Text "$root/$run/Game/Levels/Prefabs.level"),'(?m)^4 Move \d+ .*\by (\S+)').Groups[1].Value}
if($y[0] -le .11 -or !(Test-Near $y[1] .1 1e-4) -or $y[2] -ne $y[0]){throw "Values after a drag, a reset and an undo: $y"}
$looks=foreach($run in 'looks','lookBack','lookUndone'){if((Read-Text "$root/$run/Game/Levels/Room.level") -match '(?m)^LOOK (\S+) (\S+)'){[double]$Matches[1];[double]$Matches[2]}else{throw "No look in $run"}}
if(!(Test-Near $looks[0] 3 1e-4) -or !(Test-Near $looks[1] .5 1e-4) -or $looks[2] -ne 1 -or !(Test-Near $looks[3] 3 1e-4) -or !(Test-Near $looks[4] 3 1e-4)){throw "The look after typing, copying, a reset and an undo: $looks"}
if((Read-Text "$root/warm/Game/Levels/Room.level") -notmatch '(?m)^LAMPS (\S+) (\S+) (\S+)' -or $Matches[1] -ne 1 -or !(Test-Near $Matches[2] .49 .1) -or !(Test-Near $Matches[3] .15 .1)){throw 'The sun is not as warm as a light bulb'}
if((Read-Text "$root/matching/Game/Levels/Room.level") -notmatch '(?m)^LAMPS (\S+) (\S+) (\S+)' -or [double]$Matches[3] -le [double]$Matches[1]){throw 'The sun does not have the opposite color of a light bulb'}
if((Read-Text "$root/white/Game/Levels/Room.level") -notmatch '(?m)^WHITE (\S+) (\S+)' -or [double]$Matches[1] -ge -.1){throw 'A yellow wall did not make the look colder'}
$zenith=foreach($run in 'warm','sky'){(Read-Text "$root/$run/Game/Levels/Room.level").Split(' ')[10..12] -join ' '}
if($zenith[0] -eq $zenith[1]){throw 'The sky has no new colors'}
$at=Get-Object corner Small
if(!(Test-Near $at[0] 2.5 .001) -or !(Test-Near $at[1] 1.5 .001) -or !(Test-Near $at[2] -.5 .001)){throw "The corner is not on the other one: $($at[0..2])"}
foreach($side in @{run='low';y=.5,1,.5},@{run='high';y=1.5,1,1.5}){
    $y=foreach($name in 'Small','Big','Far box'){(Get-Object $side.run $name)[1]}
    if(0..2 | Where-Object {!(Test-Near $y[$_] $side.y[$_] .001)}){throw "The $($side.run) sides are not in line: $y"}
}
$x=foreach($name in 'Far box','Small','Big'){(Get-Object gaps $name)[0]}
if(0..2 | Where-Object {!(Test-Near $x[$_] (-4,-.75,3)[$_] .001)}){throw "The gaps are not equal: $x"}
if((Get-Object tips 'Far box')[20] -lt 0){throw 'The offered words did not make the command'}
if((Read-Text "$root/begun/Game/Levels/Room.level") -match '"Big"'){throw 'Down did not give back the line that was begun'}
if((Read-Text "$root/tab/Game/Levels/Room.level") -match 'Far box'){throw 'Tab did not complete a name with a space'}
'Fields passed'
