# The collider Parts in AQUA: a command cuts a cup into parts, a group gets a body, the outlines show it, and the exported game has the
# parts in its pack and shows the same as AQUA: a ball in the cup.
. "$PSScriptRoot/Testing.ps1"
$all=(Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object Cup '0 0.3 0' -Model ../Assets/Cup.obj),(Format-Object Ball '0 2 0' '0.5 0.5 0.5' 2 -Model '@sphere'),
    (Format-Object 'Player start' '0 0 -4'),(Format-Object Stool '3 1 0' -Model ''),(Format-Object Seat '0 0.5 0' '1 0.1 1' -Parent 4),(Format-Object Leg '0 0 0' '0.3 0.9 0.3' -Parent 4)
Write-Game "$root/Game" $all
$text=[Text.StringBuilder]::new();$n=0
function Add-Quad($a,$b,$c,$d){foreach($p in $a,$b,$c,$a,$c,$d){$null=$text.AppendLine("v $($p[0]) $($p[1]) $($p[2])")};$script:n+=6;$null=$text.AppendLine("f $($n-5) $($n-4) $($n-3)`nf $($n-2) $($n-1) $n")}
function At($r,$y,$k){,@(($r*[Math]::Cos($k*[Math]::PI/12)),$y,($r*[Math]::Sin($k*[Math]::PI/12)))}
foreach($k in 0..23){$l=$k+1
    Add-Quad (At .5 0 $k) (At .5 1 $k) (At .5 1 $l) (At .5 0 $l)
    Add-Quad (At .42 .1 $l) (At .42 1 $l) (At .42 1 $k) (At .42 .1 $k)
    Add-Quad (At .42 1 $l) (At .5 1 $l) (At .5 1 $k) (At .42 1 $k)
    Add-Quad @(0,0,0) (At .5 0 $k) (At .5 0 $l) @(0,0,0)
    Add-Quad @(0,.1,0) (At .42 .1 $l) (At .42 .1 $k) @(0,.1,0)
}
New-Item "$root/Game/Assets" -ItemType Directory | Out-Null
[IO.File]::WriteAllText("$root/Game/Assets/Cup.obj",$text.ToString())
Invoke-Aqua run -Game "$root/Game" -Commands 'select Cup','body dynamic','collider parts 20','select Stool','body dynamic','save','select Cup','goto 1 0.5 0','colliders 1','stop when y of Ball < 0.4','play','step 600'
Assert-File "$root/run/Studio.log" 'Stopped: y of Ball < 0\.4: it is 0\.3' ' error ' # The ball landed in the cup.
$game="$root/run/Game"
Assert-File "$game/Assets/.parts/Cup.obj.parts" '\APARTS1 20 '
if(@(Select-String '^COLLID' "$game/Levels/Room.level").Count -gt 1){throw 'Wrong level'}
$null=Invoke-Build $game "$root/Out" ''
if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$root/Out/data.pack")).ToLower().Contains('.parts/cup.obj.parts')){throw 'The pack has no parts'}
Wait-Runs (Start-Game played "$root/Out/Room.exe" -Frame 200)
'Parts passed'
