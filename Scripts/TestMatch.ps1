# Exports a level for more players and plays it twice on this computer: one game has the match, the other joins over IPv6 and a bad line and
# walks. Both must have the same places in the same steps.
param([float]$Loss=.1,[float]$Delay=.03)
. "$PSScriptRoot/Testing.ps1"
Wait-Runs (Start-Aqua export -Game "$EngineRoot/Projects/Examples" -Level Together -Commands 'export ../../out Match') -Seconds 40
$bad="--trouble $Loss $Delay --match-log"
Wait-Runs @((Start-Game host "$root/out/Match.exe" "$bad --host" -Frame 1500),
    (Start-Game guest "$root/out/Match.exe" "$bad --join ::1 --press `"$((@('Up')*50) -join '|')`"" -Frame 1200))
$theirs=@{}
Read-Rows "$root/host/match.log" | Where-Object {$_[2] -eq '2'} | ForEach-Object {$theirs[$_[0]]=$_[3]} # The last row of a step: since all began.
$rows=@(Read-Rows "$root/guest/match.log" | Where-Object {$_[1] -eq '1'})
$known=@($rows | Where-Object {$theirs[$_[0]]})
$same=@($known | Where-Object {$theirs[$_[0]] -eq $_[3]}).Count
if($known.Count -lt 10 -or $same -ne $known.Count){throw "Only $same of $($known.Count) steps are the same"}
$walked=[Math]::Abs([double]$rows[-1][7]-[double]$rows[0][7])+[Math]::Abs([double]$rows[-1][6]-[double]$rows[0][6])
if($walked -lt 2){throw "The guest walked $walked m"}
"A match over a line that loses $($Loss*100) %: $same of $($known.Count) steps are the same, and the guest walked $([Math]::Round($walked,1)) m"
