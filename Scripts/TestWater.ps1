# Water that answers: a box falls into a pool in AQUA and in the exported game, on three APIs. The rings and drops show there, and not
# with rings and splash at 0. The core test waterAnswers measures how they move.
. "$PSScriptRoot/Testing.ps1"
foreach($kind in 'rings','still'){
    $on=[int]($kind -eq 'rings')
    Write-Game "$root/$kind" (Format-Object Pool '0 -2 8' '30 4 30' -Color '0.1 0.3 0.4'),(Format-Object Bottom '0 -4 8' '30 1 30' 1),(Format-Object 'Player start' '0 0.5 -8'),(Format-Object Shore '0 -0.5 -9' '30 2 4' 1),`
        (Format-Object Wall '4 0 8' '0.5 3 30' 1),(Format-Object Box '0 6 2' '1 1 1' 2 -Color '1 0.4 0.1') 'COMPONENTS 1',"0 Water 3 height 0 rings $on splash $on" -Lamps @()
    Invoke-Aqua "$kind-aqua" -Game "$root/$kind" -Commands 'play','step 160' -Frame 90
    $null=Invoke-Build "$root/$kind" "$root/$kind-Out" ''
    Wait-Runs @($apis | ForEach-Object {Start-Game "$kind-$_" "$root/$kind-Out/Room.exe" -Frame 100 -Api $_})
}
foreach($run in 'aqua',$apis | ForEach-Object {$_}){
    $file=if($run -eq 'aqua'){'%-aqua/%-aqua.tga'}else{"%-$run/picture.tga"}
    $one,$other='rings','still' | ForEach-Object {"$root/"+$file.Replace('%',$_)}
    $p=[Picture]::new($one)
    $wide,$high=$p.Width,$p.Height
    $changed=[Picture]::Changed($one,$other,0,$wide,0,$high)
    "${run}: $changed pixels of rings and drops"
    if($changed -lt 800 -or $changed -gt $wide*$high/10){throw "Wrong rings: $run"}
}
'Water passed'
