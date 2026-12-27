# Goes through the six lessons of Learn with the mouse: the button Show me does each step. Before a step its check must fail, and after it pass.
# Then the game that the last lesson exported runs, and the project that was open before has not changed.
. "$PSScriptRoot/Testing.ps1"
$game="$root/Game"
Write-Game $game (Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0.1 -6' -Visible 0)
function Get-Sums{Get-ChildItem $game -Recurse -File | ForEach-Object {"$($_.FullName) $((Get-FileHash $_.FullName).Hash)"}}
$before=Get-Sums
New-Home $root -Export
$log=''
foreach($n in 1..6){
    $file=Get-Item "$EngineRoot/Runtime/lessons/$n *.lesson"
    $steps=(Get-Content $file | Where-Object {$_ -match '^step '}).Count
    # Show me stops the clock of the clicks until it is done. The last step of the last lesson has only words.
    Invoke-Aqua "lesson$n" '--project Game' -Commands "lesson $n" -Clicks ((@('lesson show|-')*$steps -join '|')+$(if($n -eq 6){'|lesson next|-'})) -Frame 6000
    $log=Read-Text "$root/Studio.log"
    foreach($step in 1..$steps){
        $has=$n -lt 6 -or $step -lt $steps
        foreach($word in $(if($has){'open','done'}else{'read'})){
            if($log -notmatch "Lesson $n, step ${step}: $word"){throw "Lesson $n, step $step is not $word. $(($log -split "`n" | Select-Object -Last 6) -join ' ')"}
        }
    }
    if($log -notmatch "Lesson ${n}: done"){throw "Lesson $n did not end"}
}
if((Compare-Object $before (Get-Sums))){throw 'The lessons changed the project of the user'}
$exe=Get-Item "$root/Projects/AQUA lessons/Exports/My first game/My first game.exe"
$run=Start-Game played $exe.FullName -Frame 60
Wait-Runs $run
# From the hub, a lesson that needs an earlier one, and all new again. With unsaved work, the own project stays open.
Wait-Runs @((Start-Aqua hub '--hub' -Folder "$root/hub" -Clicks 'learn|-|lesson list|-|lesson 5|-|lesson before|-|lesson list|-|lessons again|-|reset lessons|-'),
    (Start-Aqua unsaved -Game $game -Commands 'spawn box','lesson 1'))
$hub=Read-Text "$root/hub/Studio.log"
if($hub -notmatch '(?s)Lesson 1: Move.*Lesson 5: A shape.*Lesson 2: First.*Lesson 1: Move'){throw "The way through the lessons is wrong: $hub"}
Assert-File "$root/unsaved/Studio.log" 'Save or close these tabs first' $null 'Opened project My first game'
'Lessons passed: six lessons with the mouse, each check before and after its step, the game of the last one, and the own project as it was'
