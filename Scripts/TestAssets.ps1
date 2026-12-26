# Pictures in Content and the open scene follow a texture that changes, disappears and comes back while AQUA runs. Files
# that do not use it are not loaded again. Assets dragged from Content land in the scene, and a restart shows the same.
. "$PSScriptRoot/Testing.ps1"
function Write-Picture($path,$color){"P3`n8 8`n255`n"+("$color`n"*64) | Set-Content $path -Encoding ascii}
$assets="$root/Game/Assets"
Write-Level "$assets/B.prefab" (Format-Object Crate '0 1 0' '2 2 2' 1 -Texture T.ppm -Color '1 1 1')
Write-Game "$root/Game" (Format-Object Wall '0 1 0' '2 2 2' 1 -Material ../Assets/A.material -Color '1 1 1')
Write-Picture "$assets/T.ppm" '255 0 0'
Write-Picture "$assets/U.ppm" '0 160 0'
Write-Picture "$root/Game/next.ppm" '0 0 255'
(Get-Item "$root/Game/next.ppm").LastWriteTime=(Get-Date).AddMinutes(1) # AQUA finds a change by the time of the file.
foreach($m in @('A','T'),@('C','U')){"MATERIAL1`n`"$($m[1]).ppm`" 1 1 1 0.1 0.45 `"`" `"`" `"`" `"`" 0 0 0 1 1" | Set-Content "$assets/$($m[0]).material" -Encoding ascii}
$check='--project Game --ui-test --assets-check'
Wait-Runs @(foreach($api in $apis){Start-Aqua before '--ui-test --assets-check' -Frame 290 -Game "$root/Game" -Folder "$root/$api" -Api $api})
Wait-Runs @(foreach($api in $apis){Start-Aqua after $check -Frame 1190 -Folder "$root/$api" -Api $api})
foreach($api in $apis){ # The log has both runs: one picture in the first, and four in the second for a file that uses T.ppm.
    $red,$redAfter,$blue,$blueAfter=foreach($color in 2,0){foreach($run in 'before','after'){[Picture]::Mostly("$root/$api/$run.tga",$color)}}
    if($red -lt 2000 -or $blueAfter -lt 2000 -or $redAfter -gt $red/20){throw "$api shows the old picture: red $red to $redAfter, blue $blue to $blueAfter"}
    $log=Read-Text "$root/$api/Studio.log"
    foreach($want in @('A\.material',5),@('B\.prefab',5),@('C\.material',2)){
        $made=[regex]::Matches($log,"Rendered preview $($want[0])").Count
        if($made -ne $want[1]){throw "$api made the preview of $($want[0]) $made times, not $($want[1])"}
    }
    Assert-File "$root/$api/Studio.log" 'No thumbnail|failed|Cannot' 'Reloading .*U\.ppm' # The missing picture is reported, and an unchanged one not loaded again.
}
$game="$root/d3d11/Game"
Move-Item "$game/Assets/T.ppm" "$game/next.ppm"
Write-Picture "$game/Assets/T.ppm" '255 0 0'
Invoke-Aqua dropped $check -Frame 1330 -Folder "$root/d3d11"
Assert-File "$game/Levels/Room.level" '"\.\./Assets/B\.prefab"','"Box" "@box" "\.\./Assets/U\.ppm"'
Invoke-Aqua again '--project Game' -Folder "$root/d3d11"
$red,$blue=foreach($color in 2,0){[Picture]::Mostly("$root/d3d11/again.tga",$color)}
if($blue -lt 2000 -or $red -gt 500){throw "A restart shows the old picture: red $red, blue $blue"}
'Changed, missing and returned textures in Content and the scene, dragged assets and restart passed on Direct3D 11, Vulkan and OpenGL'
