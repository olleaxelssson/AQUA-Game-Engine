# Checks the incremental game: its rules, a played minute with its saved game, and pictures on all three graphics APIs.
$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot
$bin="$engine/build/cmake/bgfx"
$out="$engine/build/firstlight-test-$PID"
New-Item -ItemType Directory $out | Out-Null
$runs=@(
    @{name='played'; frame=260; args="--d3d11 --ui-test --save `"$out/night.txt`""},
    @{name='dawn';   frame=440; args="--d3d11 --ui-test --play 33 --save `"$out/dawn.txt`""},
    @{name='vulkan'; frame=90;  args='--vk --play 9 --star'},
    @{name='opengl'; frame=90;  args='--gl --play 28'}
)
$checks=Start-Process "$bin/FirstlightChecks.exe" "`"$out`"" -PassThru -NoNewWindow
$null=$checks.Handle
foreach($r in $runs){
    $r.image="$bin/firstlight-$($r.name)-$PID.tga"
    $r.process=Start-Process "$bin/Firstlight.exe" "$($r.args) --screenshot firstlight-$($r.name)-$PID --screenshot-frame $($r.frame)" -WorkingDirectory $bin -PassThru
    $null=$r.process.Handle # Keeps the exit code readable.
}
# Three games from the same start: one ends at once, one runs in its window, and one runs minimized.
Add-Type -Namespace Win -Name Api -MemberDefinition '[DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr window, int how); [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr window);'
$idle=foreach($name in 'start','shown','minimized'){
    $frames=if($name -eq 'start'){5}else{1000000} # The option also mutes the game. Its frames take real time.
    $p=Start-Process "$bin/Firstlight.exe" "--d3d11 --play 9 --save `"$out/$name.txt`" --screenshot idle-$name-$PID --screenshot-frame $frames --fixed-fps 0" -WorkingDirectory $bin -PassThru
    $null=$p.Handle
    $p
}
try{
    $until=(Get-Date).AddSeconds(8)
    while((Get-Date) -lt $until){ # The window opens late, and shows itself again while the game starts.
        $idle[2].Refresh()
        $window=$idle[2].MainWindowHandle
        if(![Win.Api]::IsIconic($window)){$null=[Win.Api]::ShowWindowAsync($window,6)}
        Start-Sleep -Milliseconds 50
    }
    if(![Win.Api]::IsIconic($window)){throw 'The window did not minimize'}
    foreach($p in $idle[1,2]){$p.Refresh();$null=$p.CloseMainWindow()}
    foreach($p in $idle){if(!$p.WaitForExit(20000)){throw 'An idle game did not close'}}
}finally{foreach($p in $idle){if(!$p.HasExited){$p.Kill()}}}
Remove-Item "$bin/idle-start-$PID.tga" -ErrorAction SilentlyContinue
$total=foreach($name in 'start','shown','minimized'){[double]((Get-Content "$out/$name.txt")[1] -split ' ')[1]}
if($total[1] -le $total[0] -or ($total[2]-$total[0]) -lt .6*($total[1]-$total[0])){throw "A minimized game does not earn: $total"}
foreach($r in $runs){
    if(!$r.process.WaitForExit(40000)){$r.process.Kill();throw "$($r.name) did not finish"}
    if($r.process.ExitCode){throw "$($r.name) failed: $($r.process.ExitCode)"}
    if(!(Test-Path $r.image)){throw "$($r.name) made no picture"}
    $colors=[IO.File]::ReadAllBytes($r.image) | Select-Object -Skip 2000 -First 400000 | Group-Object -NoElement
    if($colors.Count -lt 60){throw "$($r.name) picture is blank"}
    Move-Item $r.image "$out/$($r.name).tga"
}
if(!$checks.WaitForExit(40000)){$checks.Kill();throw 'Checks did not finish'}
if($checks.ExitCode){throw 'Checks failed'}
# 40 strikes, two fireflies (15 + 17.25), then the star: 40 light made by hand and a little from the fireflies.
$v=(Get-Content "$out/night.txt")[1] -split ' '
if([double]$v[1] -lt 40 -or [double]$v[1] -gt 43 -or $v[8] -ne '2'){throw "Unexpected saved game: $v"}
$v=(Get-Content "$out/dawn.txt")[1] -split ' '
if([double]$v[2] -lt 4 -or $v[4] -ne '1' -or [double]$v[1] -gt 5){throw "Dawn did not start a new night: $v"}
"Firstlight passed. Pictures: $out"
