# Work stays when several tabs share a material, when an open level is renamed, and when a new scene is saved. Typed
# values that a scene cannot have do not close AQUA. Undo does not bring back another scene or an old file name. Paths can have letters such as a with a ring, also in earlier files.
$EngineRoot=Split-Path $PSScriptRoot -Parent
$ErrorActionPreference='Stop'
$root=Join-Path $EngineRoot ('build/studio-checks/'+[guid]::NewGuid().ToString('N'))
$game="$root/Sp$([char]0xE5)r" # This file is ASCII, because Windows PowerShell reads scripts in the code page.
$wood="tr$([char]0xE4)d.ppm"
New-Item "$root/Runtime","$game/Assets" -ItemType Directory -Force | Out-Null
Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets" "$root/Runtime" -Recurse
New-Item "$root/.studio-test" -ItemType File | Out-Null
Write-Output $root
function Invoke-Studio($name,$frame,$flags){
    $p=Start-Process "$EngineRoot/AQUA.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "--d3d11 --screenshot $name --screenshot-frame $frame $flags"
    $null=$p.Handle # Keeps the exit code readable.
    if(!$p.WaitForExit(40000)){$p.Kill();throw "Studio did not finish: $name"}
    if($p.ExitCode){throw "Studio failed: $name. $(Get-Content "$root/Studio.log" -Tail 3)"}
}
# One static box, linked to a red material, in the code page that earlier editors used. The autosave is green.
$ansi=[Text.Encoding]::GetEncoding(1252)
$utf8=[Text.UTF8Encoding]::new($false)
function Write-Level($path,$color,$folder){
    $text="LEVEL9 1 0.8 1 -0.38 3.4 60 1 0 0.4 0.2 0.4 0.7 0.7 0.8 0.9 0.3 0.3 0.25 `"`"`n"+
        "`"Plinth`" `"@box`" `"$folder$wood`" 0 0.38 0 0 0 0 2.5 0.76 2.5 $color 0.1 0.45 1 1 0.5 0.2 1 1 -1 "+
        "`"`" `"`" `"`" `"`" 0 0 0 1 1 `"${folder}M.material`" `"`" 0 65535 0`nASSETS 0`n"
    [IO.File]::WriteAllBytes($path,$ansi.GetBytes($text))
}
Copy-Item "$root/Runtime/assets/grid.ppm" "$game/Assets/$wood"
[IO.File]::WriteAllBytes("$game/Assets/M.material",$ansi.GetBytes("MATERIAL1`n`"$wood`" 1 0 0 0.1 0.45 `"`" `"`" `"`" `"`" 0 0 0 1 1`n"))
Write-Level "$game/a.level" '1 0 0' 'Assets/'
Write-Level "$game/a.level.autosave" '0 1 0' 'Assets/'
Write-Level "$game/Assets/b.level" '1 0 0' ''
(Get-Item "$game/a.level").LastWriteTime=(Get-Date).AddMinutes(-5)
'An earlier scene' | Set-Content "$game/Untitled 1.level" -Encoding ascii
"PROJECT1`n`"Game`"`n`"a.level`"" | Set-Content "$game/Game.aqua-proj" -Encoding ascii
Invoke-Studio tabs 270 "--ui-test --tabs-check --project `"$game`""
$log=[IO.File]::ReadAllText("$root/Studio.log")
$bad=@()
$read={param($p) if(Test-Path $p){$utf8.GetString([IO.File]::ReadAllBytes($p))}else{''}}
$material=& $read "$game/Assets/M.material"
if($material -notmatch '" 0 1 0 '){$bad+="The recovered material is lost: $material"}
if(!$material.Contains("`"$wood`"") -or !(& $read "$game/a.level").Contains("`"Assets/$wood`"")){$bad+='The texture name is not in UTF-8'}
if($log -match 'Cannot|No mapping|failed'){$bad+='The log has an error'}
if(Test-Path "$game/Assets/b.level"){$bad+='Saving a renamed level made its old file again'}
$renamed=& $read "$game/Assets/c.level"
if($renamed -notmatch '(?m)^"[^"]*" "[^"]*" "[^"]*" (?:\S+ ){14}1 0\.1'){$bad+="The mass is not 0.1: $renamed"}
if($log -notmatch 'Not changed: Invalid object'){$bad+='An endless position was accepted, or not typed'}
if((& $read "$game/Untitled 1.level") -notmatch 'An earlier scene'){$bad+='A new scene was saved over an earlier one'}
foreach($n in 2,3){if(!(Test-Path "$game/Untitled $n.level")){$bad+="No Untitled $n.level"}}
if($log -match 'Unsaved changes in the'){$bad+='AQUA asks about a campaign without edits'}
# A level that is opened over another one.
Write-Level "$game/Assets/d.level" '0 1 0' ''
$d="$game/Assets/d.level"
[IO.File]::WriteAllText($d,[IO.File]::ReadAllText($d,$ansi).Replace('Plinth','Pillar'),$utf8)
Invoke-Studio undo 180 "--ui-test --undo-check --project `"$game`" --open `"$d`""
$text=& $read $d
if($text -notmatch 'Pillar' -or $text -match 'Plinth'){$bad+='Undo after Open brought back the scene before'}
if($text -match '"Box'){$bad+='Undo did not take away the box'}
if($text -notmatch 'N\.material' -or $text -match 'M\.material'){$bad+='Undo after a rename brought back the old name'}
$log=[IO.File]::ReadAllText("$root/Studio.log")
if($log -notmatch 'Deleted N\.material, used by: .*the open tab d\.level'){$bad+='Delete did not name the other tab'}
if($log -notmatch 'Unsaved changes in the campaign'){$bad+='An unsaved campaign edit was lost without a question'}
if($bad){throw ($bad -join "`n")}
'Shared materials, renamed levels, undo after open and rename, unsaved campaign, new scenes, typed limits and names in UTF-8 passed'
