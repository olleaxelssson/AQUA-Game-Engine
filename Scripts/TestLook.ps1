# Look back: a box falls while the game plays. The bar goes back with the mouse, and the box is higher again. The game itself does not change.
. "$PSScriptRoot/Testing.ps1"
Invoke-Aqua look -Commands 'goto 0 9 -8','spawn box','rename Falls','body dynamic','goto 0 3 -8','select Falls' -Clicks 'Play|-|-|-|-|-|-|-|-|look back|look bar|look -1' -Then 150,'poses here.txt','look_back 0','poses now.txt','look_back 1.2'
$then,$now=foreach($file in 'here.txt','now.txt'){(Read-Poses "$root/$file")['Falls'][1]}
if($then -lt $now+.5){throw "Falls was at $then, and is at $now"}
Assert-File "$root/Studio.log" 'Step \d+ of \d+'
"Look back checks passed: Falls at $then, now at $now"
