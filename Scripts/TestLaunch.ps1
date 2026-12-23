# Opens .aqua and .aqua-proj files with AQUA.exe: a project, a project with play, a level with commands, a game, an earlier
# project and files that must be refused.
$ErrorActionPreference='Stop'
$engine=Split-Path $PSScriptRoot -Parent
$root=Join-Path $engine ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
New-Item "$root/Runtime" -ItemType Directory -Force | Out-Null
Copy-Item "$engine/Runtime/shaders","$engine/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/Projects" -ItemType Directory | Out-Null
Copy-Item "$engine/Scripts/Data/Flux Run" "$root/Projects" -Recurse
Copy-Item "$engine/Forest.aqua" $root
"AQUA1`nproject `"Projects/Flux Run`"" | Set-Content "$root/Edit.aqua" -Encoding ascii
"AQUA1`nproject `"Projects/Flux Run`"`nplay" | Set-Content "$root/Play.aqua" -Encoding ascii
"AQUA1`ngame `"Player`"" | Set-Content "$root/Game.aqua" -Encoding ascii
New-Item "$root/Scripts" -ItemType Directory | Out-Null
Copy-Item "$engine/Scripts/Forest.txt" "$root/Scripts"
Write-Output $root
function Open-File($file,$name,$code=0){
    $p=Start-Process "$engine/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "`"$file`" --d3d11 --screenshot `"$root/$name`" --screenshot-frame 60"
    $null=$p.Handle
    if(!$p.WaitForExit(60000)){$p.Kill();throw "$file did not finish"}
    if($p.ExitCode -ne $code){throw "$file ended with $($p.ExitCode)"}
    if($code -eq 0 -and !(Test-Path "$root/$name.tga")){throw "$file made no picture"}
}
function Find-Log($text){if(!(Select-String -Quiet -SimpleMatch $text "$root/Studio.log")){throw "The log does not say: $text"}}
Open-File 'Projects/Flux Run/Flux Run.aqua-proj' project
Find-Log 'Opened project Flux Run'
Open-File 'Play.aqua' play
Find-Log 'Opened project Flux Run'
Open-File 'Forest.aqua' forest
if((Get-FileHash "$root/project.tga").Hash -eq (Get-FileHash "$root/play.tga").Hash){throw 'Play shows the editor'}
Find-Log 'Forest'
# An earlier project: opening it gives it the new file.
$old="$root/Projects/Flux Run"
$before=Get-FileHash "$old/Flux Run.aqua-proj"
Rename-Item "$old/Flux Run.aqua-proj" 'project.engine'
Open-File 'Edit.aqua' earlier
if((Test-Path "$old/project.engine") -or (Get-FileHash "$old/Flux Run.aqua-proj").Hash -ne $before.Hash){throw 'The earlier project was not converted'}
# A game: AQUA starts it and closes at once. The Player has no game here, and says so in a file.
$said="$engine/build/cmake/bgfx/player-error.txt"
Remove-Item $said -ErrorAction SilentlyContinue
$p=Start-Process "$engine/AQUA.exe" -WorkingDirectory $root -PassThru -ArgumentList "Game.aqua --d3d11 --screenshot launch --screenshot-frame 30"
$null=$p.Handle
if(!$p.WaitForExit(10000) -or $p.ExitCode -ne 0){throw 'AQUA did not hand over to the game'}
for($i=0;$i -lt 100 -and !(Test-Path $said);$i++){Start-Sleep -Milliseconds 200}
if(!(Test-Path $said)){throw 'The game did not start'}
Start-Sleep -Milliseconds 500
Remove-Item $said
"AQUA1`ngame `"../../../cmd`"" | Set-Content "$root/outside.aqua" -Encoding ascii
"AQUA1`ngame `"Missing`"" | Set-Content "$root/missing.aqua" -Encoding ascii
'text' | Set-Content "$root/text.aqua" -Encoding ascii
foreach($bad in 'outside.aqua','missing.aqua','text.aqua','none.aqua'){Open-File $bad refused 1}
# The link in Windows, under a key of its own: made, kept for another program, and repaired when AQUA.exe moved.
$key='Software\AQUA-test-'+[guid]::NewGuid().ToString('N')
function Set-Links{$p=Start-Process "$engine/AQUA.exe" -PassThru -Wait -ArgumentList "--link-files $key\";if($p.ExitCode){throw 'Linking failed'}}
function Get-Link($name){(Get-Item "HKCU:\$key\$name").GetValue('')}
$command="`"$engine\AQUA.exe`" `"%1`""
try{
    Set-Links
    foreach($type in '.aqua','.aqua-proj'){if((Get-Link "$(Get-Link $type)\shell\open\command") -ne $command){throw "$type is not linked"}}
    # Each type has a picture of its own in AQUA.exe. A link from before the pictures gets them.
    Add-Type -Name Icons -Namespace Test -MemberDefinition '[DllImport("shell32.dll",CharSet=CharSet.Unicode)] public static extern uint ExtractIconEx(string file,int index,IntPtr[] large,IntPtr[] small,uint count);'
    foreach($id in 'AQUA.Launch','AQUA.Project'){
        $icon=Get-Link "$id\DefaultIcon"
        if($icon -notmatch '^"(.+)",(-\d)$' -or [Test.Icons]::ExtractIconEx($Matches[1],[int]$Matches[2],[IntPtr[]]::new(1),$null,1) -ne 1){throw "$id has no picture: $icon"}
    }
    if([Test.Icons]::ExtractIconEx("$engine\AQUA.exe",-1,$null,$null,0) -ne 3){throw 'AQUA.exe has no icons'}
    Remove-Item "HKCU:\$key\AQUA.Project\DefaultIcon"
    Set-Links
    if(!(Get-Link 'AQUA.Project\DefaultIcon')){throw 'An earlier link got no picture'}
    Set-Item "HKCU:\$key\AQUA.Launch\shell\open\command" '"C:\gone\AQUA.exe" "%1"'
    Set-Links
    if((Get-Link 'AQUA.Launch\shell\open\command') -ne $command){throw 'The link to a missing AQUA.exe was not repaired'}
    Set-Item "HKCU:\$key\.aqua" 'Other.Program'
    Set-Links
    if((Get-Link '.aqua') -ne 'Other.Program'){throw 'The link to another program was replaced'}
}finally{Remove-Item "HKCU:\$key" -Recurse -ErrorAction SilentlyContinue}
'Windows link, project file, play, level with commands, earlier project, game and refused files passed'
