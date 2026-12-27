# Builds a project from the command line, finds five faults in a broken copy, joins two branches with Git, and does the same work
# in the windows of AQUA.
. "$PSScriptRoot/Testing.ps1"
function Write-Room($game,$level='Room',$start='Player start',$eye='Crate',$texture,$parts=@(),$files=@()){
    Write-Game $game (Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object $start '0 0.1 -6' -Visible 0),(Format-Object Crate '3 0.5 0' -Body 1 -Texture $texture),
        (Format-Object Eye '3 4 -4' '0.2 0.2 0.2') (@("COMPONENTS $(1+$parts.Count)")+$parts+'3 Camera 1 on 0'+$files+"TEXTS 1`n3 0 `"$eye`"") $level
}
Write-Room "$root/Game"
# The same project with five faults.
Write-Room "$root/Broken" Next Somewhere
[IO.File]::WriteAllText("$root/Broken/Levels/Torn.level",'LEVEL9 40 1')
Write-Room "$root/Broken" -eye Nobody -texture gone.png -parts '2 Strange 0','2 Exit 0' -files "FILES 1`n2 1 `"Next.level`""
$good=Start-Build "$root/Game" "$root/Out" '' "$root/good.xml"
Wait-Runs (Start-Build "$root/Broken" "$root/BadOut") 1
Wait-Runs $good
Assert-File "$root/BadOut.txt" 'gone\.png','Strange','Nobody','Next\.level, which has no object named Player start','Torn\.level'
[xml]$xml=Read-Text "$root/good.xml"
if($xml.testsuite.failures -ne '0' -or $xml.testsuite.tests -ne '3'){throw 'Wrong JUnit report'}
if(!(Test-Path "$root/Out/data.pack") -or (Test-Path "$root/BadOut")){throw 'Wrong exports'}
Wait-Runs (Start-Game built "$root/Out/Room.exe" -Frame 60)
# In AQUA: a new name for the crate, and the camera still finds it. The old version is what the scene is compared with.
Invoke-Aqua run -Game "$root/Game" -Commands 'select Crate','rename Box','goto 9 1 0','spawn sphere','save','compare ../../Game/Levels/Room.level' -Clicks '-|-|take Sphere|-|-' -Then 150,'save','check' -Frame 200
$level="$root/run/Game/Levels/Room.level"
Assert-File $level '3 0 "Box"','^IDS( [0-9a-f]+){4}\s*$' '"Sphere"' # The link followed, there are ids, and Take removed the sphere.
Assert-File "$root/run/Studio.log" '1 component now names it Box','3 differences','Check of the project: The project has no problems'
# The project gets a version and a setting for new players. It becomes a template, and the hub makes a project from that, which exports.
Invoke-Aqua setup -Game "$root/Game" -Clicks 'file menu|project settings|project version|type:1.5|first full|project save|file menu|save template|template name|type:Hall|template save'
Assert-File "$root/setup/Game/Game.aqua-proj" 'version "1\.5"','first full 1'
Invoke-Aqua made '--hub' -Folder "$root/setup" -Clicks 'new project|my templates|template Hall|create project|tools'
$made=Get-Item "$root/setup/My Project/*.aqua-proj"
Assert-File $made.FullName '"My Project"','version "1\.5"','first full 1'
Wait-Runs (Start-Build $made.DirectoryName "$root/MadeOut")
Wait-Runs (Start-Game versioned "$root/MadeOut/My Project.exe" '--press Escape' -Frame 60)
Invoke-Aqua gone '--hub' -Folder "$root/setup" -Clicks 'new project|my templates|right:template Hall|delete template|cancel project'
if(Test-Path "$root/setup/Templates/Hall"){throw 'The template is still there'}
# Git: one branch moves the box, and the other paints it. Both change the same line.
function Invoke-Git{$ErrorActionPreference='Continue';& git -C "$root/Joined" @args 2>&1 | Out-String} # Git also writes messages to the error stream.
function Save-Version($name,$text){[IO.File]::WriteAllText("$root/Joined/Room.level",$text);$null=Invoke-Git add -A;$null=Invoke-Git commit -qm $name}
New-Item "$root/Joined" -ItemType Directory | Out-Null
$null=Invoke-Git init -q -b main
$null=Invoke-Git config user.email 'test@localhost'
$null=Invoke-Git config user.name 'Test'
$null=Invoke-Git config merge.aqua.driver "'$($aqua.Replace('\','/'))' --merge %O %A %B %P"
[IO.File]::WriteAllText("$root/Joined/.gitattributes","*.level merge=aqua`n")
$base=[IO.File]::ReadAllText($level)
Save-Version Start $base
$null=Invoke-Git checkout -qb other
Save-Version Move $base.Replace('"Box" "@box" "" 3 0.5 0','"Box" "@box" "" 3 0.5 7')
$null=Invoke-Git checkout -q main
Save-Version Paint ($base -replace '("Box" "@box" "" 3 0.5 0 0 0 0 1 1 1) \S+ \S+ \S+','$1 0.1 0.2 0.3')
$told=Invoke-Git merge -q other -m Join
if((Read-Text "$root/Joined/Room.level") -notmatch '"Box" "@box" "" 3 0.5 7 0 0 0 1 1 1 0.1\S* 0.2\S* 0.3'){throw "Git did not join the levels: $told"}
if((Invoke-Git status --porcelain).Trim()){throw 'The join left files behind'}
'Project checks passed: build, five faults, links, compare, settings, templates and Git'
