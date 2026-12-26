# Uses the Brain window as a person does: adds a character with a ready-made brain, adds parts to it, changes, moves, removes
# and takes back, and gives a second object the same file. Then it plays, and the example level shows what characters know.
param([switch]$Keep) # Leaves the pictures.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Ground '0 -0.5 0' '40 1 40' 1)
$minds=@{Game="$EngineRoot/Projects/Examples";Level='Minds'}
$runs=(Start-Aqua make -Game "$root/Game" -Commands 'goto 0 0 0' -Clicks 'right:below the rows|Character with a brain|+ Guard|-|part 0|+ part|+ part steps|-|+ part|+ part say|-|part text|type:Hello|-|+ part|+ part wait|-|part earlier|-|Save|-|-'),
      (Start-Aqua edit -Game "$root/Game" -Commands 'spawn bean','body static','brain Animal' -Clicks 'part 1|part delete|-|brain undo|-|part 1|part later|-|part 1|part delete|-|Save|-|-'),
      (Start-Aqua live @minds -Commands 'select "Wolf 1"','workspace Normal','minds 1','goto 4 0 6','play','step 420' -Clicks 'commands|type:Brain|-|brain show all|-|-'),
      (Start-Aqua fight @minds -Commands 'select "Red 1"','minds 1','goto 0 0 0','play','step 150' -Clicks '-|-')
Wait-Runs $runs
foreach($r in $runs){Assert-File $r.log $null '\berror\b.*'}
if($Keep){$runs.picture}
Assert-File "$root/make/Game/Brains/Guard.brain" '  steps ""\n    wait ""\n    say "Hello"\n\z'
Assert-File "$root/make/Game/Levels/Room.level" '^1 Team ','^1 Senses ','^1 Brain ','^1 HealthComponent '
$cut="$root/edit/Game/Brains/Animal.brain"
Assert-File $cut 'distance 20'
if(@(Get-Content $cut | Where-Object {$_ -match '^  if '}).Count -ne 1){throw 'A removal, undo, a shift and a removal did not leave one choice'}
'A new character, the parts of its brain, undo, and two pictures of play passed'
if(!$Keep){Remove-Item $root -Recurse -Force}
