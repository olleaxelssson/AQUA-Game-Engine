# Test players in AQUA: they find a pit, a hole and a coin behind walls in a level, AQUA shows them, and watching a finding ends where it was found.
# The command line gives the same findings, and a level without faults gives none.
. "$PSScriptRoot/Testing.ps1"
$limit=100
function Write-Faults($game,$faults){
    $all=@()
    foreach($x in 0..4){foreach($z in 0..4){
        if(!($faults -and $x -eq 1 -and $z -eq 3)){$all+=Format-Object Tile "$($x*4-8) $(if($faults -and $x -eq 3 -and $z -eq 3){-5}else{-2}) $($z*4-8)" '4 4 4' 1}
    }}
    foreach($s in -1,1){$all+=Format-Object Wall "$($s*10.5) 0 0" '1 8 22' 1;$all+=Format-Object Wall "0 0 $($s*10.5)" '22 8 1' 1}
    if($faults){foreach($s in -1,1){$all+=Format-Object Room "$(-8+$s*1.2) 1.5 -8" '0.3 3 2.7' 1;$all+=Format-Object Room "-8 1.5 $(-8+$s*1.2)" '2.7 3 0.3' 1}}
    $all+=Format-Object 'Player start' '0 0 -4'
    $coins=$all.Count
    $all+=Format-Object Coin '4 0.6 0' '0.6 0.6 0.6' 1 -Trigger 1
    $all+=Format-Object 'Far coin' '-8 0.6 -8' '0.6 0.6 0.6' 1 -Trigger 1
    Write-Game $game $all "COMPONENTS 2`n$coins Vanish 0`n$($coins+1) Vanish 0"
}
Write-Faults "$root/Good" $false
Write-Faults "$root/Bad" $true
Wait-Runs @((Start-Build "$root/Good" "$root/good-out" '--test-players 120'),(Start-Build "$root/Bad" "$root/bad-out" '--test-players 120'),
    (Start-Aqua found -Game "$root/Bad" -Commands 'goto 0 0 0','explore 2 120' -Clicks '-|-|-|-|watch Stuck|-|-|-' -Frame 700))
Assert-File "$root/good-out.txt" 'Test players' 'Stuck|Fell out|Not reached'
foreach($file in 'bad-out.txt','found/Studio.log'){Assert-File "$root/$file" 'Stuck','Fell out','Far coin' '(?<!Far )[Cc]oin.*Not reached|Not reached Coin'}
$log=Read-Text "$root/found/Studio.log"
if($log -notmatch 'The end of the recorded play\. The player is (\S+) m from'){throw 'Nobody watched the finding'}
if([float]$Matches[1] -gt .1){throw "The finding ends $($Matches[1]) m from its place"}
'Test players passed'
