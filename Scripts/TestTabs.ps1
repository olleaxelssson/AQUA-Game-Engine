# Work stays when several tabs share a material, when an open level is renamed, and when a new scene is saved. Typed
# values that a scene cannot have do not close AQUA. Undo does not bring back another scene or an old file name. Paths can have letters such as a with a ring, also in earlier files.
. "$PSScriptRoot/Testing.ps1"
$limit=40
New-Home $root
$game="$root/Sp$([char]0xE5)r" # This file is ASCII, because Windows PowerShell reads scripts in the code page.
$wood="tr$([char]0xE4)d.ppm"
New-Item "$game/Assets" -ItemType Directory | Out-Null
# One static box, linked to a red material, in the code page that earlier editors used. The autosave is green.
$ansi=[Text.Encoding]::GetEncoding(1252)
function Save-Box($path,$color,$folder,$name='Plinth'){
    Write-Level $path (Format-Object $name '0 0.38 0' '2.5 0.76 2.5' 1 -Color $color -Texture "$folder$wood" -Material "${folder}M.material")
    if($name -eq 'Plinth'){[IO.File]::WriteAllText($path,[IO.File]::ReadAllText($path),$ansi)}
}
Copy-Item "$root/Runtime/assets/grid.ppm" "$game/Assets/$wood"
[IO.File]::WriteAllText("$game/Assets/M.material","MATERIAL1`n`"$wood`" 1 0 0 0.1 0.45 `"`" `"`" `"`" `"`" 0 0 0 1 1`n",$ansi)
Save-Box "$game/a.level" '1 0 0' 'Assets/'
Save-Box "$game/a.level.autosave" '0 1 0' 'Assets/'
Save-Box "$game/Assets/b.level" '1 0 0'
(Get-Item "$game/a.level").LastWriteTime=(Get-Date).AddMinutes(-5)
'An earlier scene' | Set-Content "$game/Untitled 1.level" -Encoding ascii
"PROJECT1`n`"Game`"`n`"a.level`"" | Set-Content "$game/Game.aqua-proj" -Encoding ascii
Invoke-Aqua tabs "--ui-test --tabs-check --project `"$game`"" -Frame 270
$log=Read-Text "$root/Studio.log"
$bad=@()
function Read-Saved($path){if(Test-Path $path){Read-Text $path}else{''}}
$material=Read-Saved "$game/Assets/M.material"
if($material -notmatch '" 0 1 0 '){$bad+="The recovered material is lost: $material"}
if(!$material.Contains("`"$wood`"") -or !(Read-Saved "$game/a.level").Contains("`"Assets/$wood`"")){$bad+='The texture name is not in UTF-8'}
if($log -match 'Cannot|No mapping|failed'){$bad+='The log has an error'}
if(Test-Path "$game/Assets/b.level"){$bad+='Saving a renamed level made its old file again'}
$renamed=Read-Saved "$game/Assets/c.level"
if($renamed -notmatch '(?m)^"[^"]*" "[^"]*" "[^"]*" (?:\S+ ){14}1 0\.1'){$bad+="The mass is not 0.1: $renamed"}
if($log -notmatch 'Not changed: Invalid object'){$bad+='An endless position was accepted, or not typed'}
if((Read-Saved "$game/Untitled 1.level") -notmatch 'An earlier scene'){$bad+='A new scene was saved over an earlier one'}
foreach($n in 2,3){if(!(Test-Path "$game/Untitled $n.level")){$bad+="No Untitled $n.level"}}
if($log -notmatch 'Rendered preview M\.material'){$bad+='No picture of the material'}
if($log -match 'Unsaved changes in the'){$bad+='AQUA asks about a campaign without edits'}
# A level that is opened over another one.
$d="$game/Assets/d.level"
Save-Box $d '0 1 0' '' Pillar
Invoke-Aqua undo "--ui-test --undo-check --project `"$game`" --open `"$d`"" -Frame 180
$text=Read-Saved $d
if($text -notmatch 'Pillar' -or $text -match 'Plinth'){$bad+='Undo after Open brought back the scene before'}
if($text -match '"Box'){$bad+='Undo did not take away the box'}
if($text -notmatch 'N\.material' -or $text -match 'M\.material'){$bad+='Undo after a rename brought back the old name'}
$log=Read-Text "$root/Studio.log"
if($log -notmatch 'Deleted N\.material, used by: .*the open tab d\.level'){$bad+='Delete did not name the other tab'}
if($log -notmatch 'Unsaved changes in the campaign'){$bad+='An unsaved campaign edit was lost without a question'}
if($bad){throw ($bad -join "`n")}
'Shared materials, renamed levels, undo after open and rename, unsaved campaign, new scenes, typed limits and names in UTF-8 passed'
