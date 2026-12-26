# Goes through the menus of an exported game with keys, and reads what it says. The voice of Windows is on, but without sound.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Ground '0 -0.5 0' '40 1 40' 1),(Format-Object 'Player start' '0 0.1 -6' -Visible 0),(Format-Object Door '0 0.5 -5'),
    (Format-Object Shop -Model ''),(Format-Object Buy -Model '' -Parent 3),(Format-Object Mystery -Model '' -Parent 3) `
    'COMPONENTS 4','2 Press 1 distance 5','3 Canvas 2 menu 1 key 1','4 Button 0','5 Button 1 y 100','TEXTS 2','2 0 "Open the door"','4 0 "Buy a lamp: 5"'
$null=Invoke-Build "$root/Game" "$root/Out"
Assert-File "$root/Out.txt" 'warning .*"Mystery".*no words' '"Buy"' # Only one button has no words.
Wait-Runs (Start-Game menus "$root/Out/Room.exe" '--speech-log --press "F2|Esc|Down|Down|Enter|Left|Left|Down|Esc|Tab|Down|Esc"' -Frame 300)
$said=@(Get-Content "$root/menus/speech.log")
$said
$wanted='Speak menus: On','*Open the door','Room. Resume. button. 1 of *','Controls. button. 2 of *','Settings. button. 3 of *','Settings. Sound. slider. 100 %. 1 of *','95 %','90 %','Music. slider. 100 %. 2 of *','Buy a lamp: 5. button. 1 of 2'
$at=0
foreach($line in $said){if($at -lt $wanted.Count -and $line -like $wanted[$at]){$at++}}
if($at -lt $wanted.Count){throw "It did not say: $($wanted[$at])"}
Assert-File "$root/menus/Settings.txt" '(?s)sound 0.9\b.*speak 1'
'The menus speak'
