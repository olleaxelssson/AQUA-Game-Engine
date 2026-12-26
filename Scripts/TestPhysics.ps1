# Builds a scene with solid plants, a motor and a joint that breaks in AQUA, exports it, and walks into the plants in the game.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root -Export
$rows=(Format-Object 'Player start' '0 0 -14'),(Format-Object Tree '200 0 0' '0.2 6 0.2' -Visible 0),(Format-Object Arm '10 3 -10' '3 0.2 0.2' 2 -Mass 2),(Format-Object Lamp '-10 6 -10' '0.5 0.5 0.5' 2 -Mass 20)
foreach($kind in @('Solid','0.3'),@('Soft','0')){
    $name,$trunk=$kind
    Write-Level "$root/$name.level" $rows
    Invoke-Aqua $name "--open $name.level" -Frame 90 -Commands 'select Arm','joint hinge','component Motor turn 45','select Lamp','joint rope','component Break force 100','terrain 32 60',"plants Tree 0.8 1 1 1 300 $trunk",'plant 1 0 0 5 4','save',"export out/$name $name"
    Assert-File "$root/Studio.log" 'Planted [5-9]\d','Exported' '\[error\]|Unknown|Usage'
}
Set-Content "$root/route.txt" '0 20 4' -Encoding ascii
$games=foreach($name in 'Solid','Soft'){foreach($api in $apis){Start-Game "$name-$api" "$root/out/$name/$name.exe" '--route ../route.txt --progress' -Api $api}}
foreach($g in $games){
    # Around the wood would also reach the end, so a blocked player walks on the spot. 12 s are enough for the 34 m at 4 m/s.
    $until=(Get-Date).AddSeconds(45)
    do{Start-Sleep -Milliseconds 300;$rows=@(Get-Content "$($g.cwd)/route.log" -ErrorAction SilentlyContinue)}while(!$g.process.HasExited -and $rows.Count -lt 1500 -and (Get-Date) -lt $until)
    $soft=$g.name -like 'Soft*'
    if($soft){$null=$g.process.WaitForExit(20000)}
    if(!$g.process.HasExited){$g.process.Kill();$g.process.WaitForExit()}
    $z=[double]($rows[-2] -split ' ')[5]
    "$($g.name): z $z"
    if(!$soft){
        if($z -gt -3 -or $z -lt -7){Stop-Test 'The plants did not stop the player'}
        continue
    }
    if($z -lt 15){Stop-Test 'The player did not get through soft plants'}
    # The saved progress has the poses: the motor turned the arm, and the rope let go of a lamp of 200 N.
    $poses=[IO.File]::ReadAllLines("$($g.cwd)/Progress.txt") | Where-Object {($_.Trim() -split ' ').Count -eq 13}
    $arm=$poses[2] -split ' ';$lamp=$poses[3] -split ' '
    if(!(Test-Near ([Math]::Abs([double]$arm[11])) .785 .05)){Stop-Test "The motor does not turn the arm: $arm"}
    if([double]$lamp[1] -gt 1){Stop-Test "The rope did not break: $lamp"}
}
'Solid and soft plants, a motor and a breaking joint from AQUA to the exported game passed on Direct3D 11, Vulkan and OpenGL'
