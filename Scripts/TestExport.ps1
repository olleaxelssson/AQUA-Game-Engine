# Exports a level with Studio, moves the result to a folder with an unusual name, and plays it there on Direct3D 12.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root -Export
New-Item "$root/mine" -ItemType Directory | Out-Null
Set-Content "$root/mine/diary.txt" 'Keep me'
$name='Test Game'
$away=Join-Path $env:TEMP ("engine export $([char]0x044F)$([char]0x6728) $PID")
try{
    # A script and a moving object in the level, a marked start, and the export twice: the second replaces the first.
    Invoke-Aqua prepare -Commands 'select plinth','component BobbingComponent height 0.2','sound Runtime/assets/chime.mp3 play 1 0 1','goto 3 1 -4','spawn box','save'
    $level=(Read-Text "$root/Studio.level") -replace '(?s)(.*)"Box[^"]*"','$1"Player start"'
    if(!$level.Contains('"Player start"')){throw 'No box in the level'}
    [IO.File]::WriteAllText("$root/Studio.level",$level)
    Invoke-Aqua export -Commands "export `"out/$name`" `"$name`"","export `"out/$name`" `"$name`""
    Assert-File "$root/Studio.log" 'Exported'
    Invoke-Aqua refuse -Commands "export mine `"$name`""
    Assert-File "$root/Studio.log" 'has other files in it'
    if((Get-Content "$root/mine/diary.txt") -ne 'Keep me' -or @(Get-ChildItem "$root/mine").Count -ne 1){throw 'Export changed another folder'}
    & "$PSScriptRoot/Unpack.ps1" "$root/out/$name/data.pack" "$root/unpacked"
    $made=Get-ChildItem "$root/out/$name","$root/unpacked" -Recurse -File
    foreach($need in "$name.exe",'Licenses.txt','game.level','game.txt','chime.mp3','vcruntime140.dll','msvcp140.dll'){if($made.Name -notcontains $need){throw "The game has no $need"}}
    if(!@($made | Where-Object Extension -eq '.picture').Count){throw 'The game has no prepared pictures'}
    Assert-File "$root/out/$name/Licenses.txt" 'Morten S\. Mikkelsen','Mikulas Florek','Advanced Micro Devices','2016 MJP','Omar Cornut','Eduardo Doria'
    if(Test-Path "$root/out/$name/data*" -Exclude data.pack){throw 'The export left its working folder'}
    $formats=@(Get-ChildItem "$root/unpacked/shaders" -Directory)
    if($formats.Count -ne 1 -or $formats[0].Name -ne 'dxil' -or !(Test-Path "$root/unpacked/shaders/dxil/fs_lit.bin")){
        throw 'Expected only the Direct3D 12 shader pack'
    }
    Assert-File "$root/unpacked/game.level" $null ':[/\\]' # A folder of this computer.
    Move-Item "$root/out/$name" $away
    $runs=@(foreach($api in $apis){Start-Game $api "$away/$name.exe" '--ui-test' -Frame 140 -Api $api})
    $dll=$null
    for($i=0;$i -lt 60 -and !$dll -and !$runs[0].process.HasExited;$i++){
        Start-Sleep -Milliseconds 50
        $dll=(Get-Process -Id $runs[0].process.Id).Modules | Where-Object ModuleName -eq 'vcruntime140.dll' | Select-Object -First 1
    }
    if($dll.FileName -notlike '*engine export*'){throw "The game does not use its own C++ runtime, but: $($dll.FileName)"}
    "C++ runtime: $($dll.FileName)"
    Wait-Runs $runs
    foreach($api in $apis){
        $colors=[IO.File]::ReadAllBytes("$root/$api/picture.tga") | Select-Object -Skip 2000 -First 400000 | Group-Object -NoElement
        if($colors.Count -lt 60){throw "$api picture is blank"}
        # Frame, feet, on the ground, components that run, menu, sounds that play.
        $from,$to=Read-Rows "$root/$api/player.log"
        if(!(Test-Near $from[1] 3 .1) -or !(Test-Near $from[3] -4 .1)){throw "$api starts at $from"}
        $ahead=[double]$to[3]-[double]$from[3]
        $walked=[Math]::Sqrt([Math]::Pow([double]$to[1]-[double]$from[1],2)+$ahead*$ahead)
        if($walked -lt 1.5 -or $walked -gt 4 -or $ahead -lt $walked*.95){throw "$api walked $walked m, from $from to $to"}
        if($to[7] -ne '1'){throw "$api plays no sound: $to"}
        if($from[4] -ne '1' -or $from[5] -ne '1'){throw "$api is not on the ground, or its script does not run: $from"}
    }
}finally{
    if(Test-Path $away){Remove-Item -LiteralPath $away -Recurse -Force}
}
'Export from Studio, replace an export, refuse a folder in use, own C++ runtime, folder with another alphabet, start point, walking, a script and a sound passed on Direct3D 12'
