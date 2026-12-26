# Opens .aqua and .aqua-proj files with AQUA.exe: a project, a project with play, a level with commands, a game, an earlier
# project and files that must be refused.
. "$PSScriptRoot/Testing.ps1"
New-Home $root
$old="$root/Projects/Flux Run"
New-Item "$root/Projects","$root/Scripts" -ItemType Directory | Out-Null
Copy-Item "$PSScriptRoot/Data/Flux Run" $old -Recurse
Copy-Item "$EngineRoot/Forest.aqua" $root
Copy-Item "$PSScriptRoot/Forest.txt" "$root/Scripts"
function Open-File($file,$name,$code=0){
    Wait-Runs (Start-Run $file $aqua $root "`"$file`" --d3d11 --screenshot `"$root/$name`" --screenshot-frame 60" "$root/Studio.log" "$root/$name.tga") $code
}
function Open-Launcher($name,$lines,$code=0){
    "AQUA1`n$lines" | Set-Content "$root/$name.aqua" -Encoding ascii
    Open-File "$name.aqua" $name $code
}
$log="$root/Studio.log"
Open-File 'Projects/Flux Run/Flux Run.aqua-proj' project
Assert-File $log 'Opened project Flux Run'
Remove-Item $log
Open-Launcher play "project `"Projects/Flux Run`"`nplay"
Assert-File $log 'Opened project Flux Run'
if((Get-FileHash "$root/project.tga").Hash -eq (Get-FileHash "$root/play.tga").Hash){throw 'Play shows the editor'}
Open-File 'Forest.aqua' forest
Assert-File $log 'Forest'
# An earlier project: opening it gives it the new file.
$before=Read-Text "$old/Flux Run.aqua-proj"
Rename-Item "$old/Flux Run.aqua-proj" 'project.engine'
Open-Launcher edit 'project "Projects/Flux Run"'
if((Test-Path "$old/project.engine") -or (Read-Text "$old/Flux Run.aqua-proj") -ne $before){throw 'The earlier project was not converted'}
# A game: AQUA starts it and closes at once. The Player has no game here, and says so in a file.
$said="$EngineRoot/build/cmake/bgfx/player-error.txt"
Remove-Item $said -ErrorAction SilentlyContinue
"AQUA1`ngame `"Player`"" | Set-Content "$root/Game.aqua" -Encoding ascii
Wait-Runs (Start-Run 'The game file' $aqua $root 'Game.aqua --d3d11 --screenshot launch --screenshot-frame 30') -Seconds 10
for($i=0;$i -lt 100 -and !(Test-Path $said);$i++){Start-Sleep -Milliseconds 200}
if(!(Test-Path $said)){throw 'The game did not start'}
Start-Sleep -Milliseconds 500
Remove-Item $said
Open-Launcher outside 'game "../../../cmd"' 1
Open-Launcher missing 'game "Missing"' 1
'text' | Set-Content "$root/text.aqua" -Encoding ascii
foreach($bad in 'text.aqua','none.aqua'){Open-File $bad refused 1}
# The link in Windows, under a key of its own: made, kept for another program, and repaired when AQUA.exe moved.
$key='Software\AQUA-test-'+[guid]::NewGuid().ToString('N')
function Set-Links{Wait-Runs (Start-Run 'Linking' $aqua $root "--link-files $key\")}
function Get-Link($name){(Get-Item "HKCU:\$key\$name").GetValue('')}
$command="`"$EngineRoot\AQUA.exe`" `"%1`""
try{
    Set-Links
    foreach($type in '.aqua','.aqua-proj'){if((Get-Link "$(Get-Link $type)\shell\open\command") -ne $command){throw "$type is not linked"}}
    # Each type has a picture of its own in AQUA.exe. A link from before the pictures gets them.
    Add-Type -Name Icons -Namespace Test -MemberDefinition '[DllImport("shell32.dll",CharSet=CharSet.Unicode)] public static extern uint ExtractIconEx(string file,int index,IntPtr[] large,IntPtr[] small,uint count);'
    foreach($id in 'AQUA.Launch','AQUA.Project'){
        $icon=Get-Link "$id\DefaultIcon"
        if($icon -notmatch '^"(.+)",(-\d)$' -or [Test.Icons]::ExtractIconEx($Matches[1],[int]$Matches[2],[IntPtr[]]::new(1),$null,1) -ne 1){throw "$id has no picture: $icon"}
    }
    if([Test.Icons]::ExtractIconEx("$EngineRoot\AQUA.exe",-1,$null,$null,0) -ne 3){throw 'AQUA.exe has no icons'}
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
