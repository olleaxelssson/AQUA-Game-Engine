# What the test scripts share. Each begins with: . "$PSScriptRoot/Testing.ps1". That empties the folder of the test, $root, and prints its name.
# AQUA and exported games run there in hidden windows. A failure throws, and stops the programs that still run.
$ErrorActionPreference='Stop'
$EngineRoot=Split-Path $PSScriptRoot -Parent
$aqua=if($env:AQUA_EXE){$env:AQUA_EXE}else{"$EngineRoot/AQUA.exe"}
$player=if($env:AQUA_PLAYER){$env:AQUA_PLAYER}else{"$EngineRoot/build/cmake/bgfx/Player.exe"}
$apis='d3d11','vk','gl'
$limit=60 # Seconds that Wait-Runs gives its programs.
$window='Hidden'
$started=[Collections.ArrayList]::new()
# One folder for each test, so that old results do not fill the disk. Do not run the same test twice at the same time.
$test=[IO.Path]::GetFileNameWithoutExtension($MyInvocation.PSCommandPath)
if(!$test){throw 'Testing.ps1 is for test scripts'}
$root="$EngineRoot/build/studio-checks/$test".Replace('\','/')
New-Item $root -ItemType Directory -Force | Get-ChildItem -Force | Remove-Item -Recurse -Force # Not the folder itself: a window can be open there.
Write-Output $root

# Programs. A run has a name, its folder (cwd), its process, and the picture that it leaves.
function Start-Run($name,$program,$folder,$arguments,$log,$picture){
    New-Item $folder -ItemType Directory -Force | Out-Null
    $run=@{name=$name;cwd=$folder;log=$log;picture=$picture;process=Start-Process $program $arguments -WorkingDirectory $folder -WindowStyle $window -PassThru}
    $null=$run.process.Handle # Keeps the exit code readable.
    $null=$started.Add($run)
    $run
}
function Stop-Test($why){
    $started | Where-Object {!$_.process.HasExited} | ForEach-Object {$_.process.Kill()}
    throw $why
}
function Wait-Runs($runs,$code=0,$seconds=$limit){
    $until=(Get-Date).AddSeconds($seconds)
    foreach($r in $runs){
        if(!$r.process.WaitForExit([Math]::Max(1,($until-(Get-Date)).TotalMilliseconds))){Stop-Test "$($r.name) did not finish"}
    }
    foreach($r in $runs){
        if($r.process.ExitCode -ne $code){Stop-Test "$($r.name) ended with $($r.process.ExitCode): $(Get-Content $r.log -Tail 5 -ErrorAction SilentlyContinue)"}
        if($r.picture -and !$code -and (Get-Item $r.picture).Length -lt 1000000){Stop-Test "$($r.name) left an incomplete picture"}
    }
}
# A folder in which AQUA works as in the engine folder. The file .studio-test lets --ui-test move the mouse.
function New-Home($folder,[switch]$Export){
    New-Item "$folder/Runtime" -ItemType Directory -Force | Out-Null
    Copy-Item "$EngineRoot/Runtime/shaders","$EngineRoot/Runtime/assets","$EngineRoot/Runtime/lessons" "$folder/Runtime" -Recurse -Exclude *.autosave # Work that the user has not saved would open a window over the test.
    New-Item "$folder/.studio-test" -ItemType File | Out-Null
    if(!$Export){return}
    New-Item "$folder/build/cmake/bgfx" -ItemType Directory -Force | Out-Null
    Copy-Item $player "$folder/build/cmake/bgfx/Player.exe"
    Copy-Item "$EngineRoot/build/cmake/bgfx/redist" "$folder/build/cmake/bgfx" -Recurse
    foreach($license in Get-Item "$EngineRoot/ThirdParty/*/LICENSE*","$EngineRoot/ThirdParty/bgfx/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/*/LICENSE*","$EngineRoot/ThirdParty/bimg/3rdparty/tinyexr/deps/miniz/LICENSE*"){
        $to=$folder+$license.FullName.Substring($EngineRoot.Length)
        New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
        Copy-Item $license.FullName $to
    }
}
# AQUA in $Folder, which becomes a home. -Game: a copy of this project, in a folder for this run, and -Level is where it begins.
# -Commands run at the start, and -Then is a frame and the commands from there on. -Clicks has a step for each ten frames.
function Start-Aqua($name,$flags,$Clicks,$Frame=50+10*($Clicks -split '\|').Count,$Game,$Level,$Folder=$(if($Game){"$root/$name"}else{$root}),$Commands,$Then,$Api='d3d11'){
    if(!(Test-Path "$Folder/Runtime")){New-Home $Folder -Export:("$Commands" -match 'export ')}
    if($Game){Copy-Item $Game "$Folder/Game" -Recurse;$flags="--project Game $flags"}
    if($Level){Write-Project "$Folder/Game" $Level}
    if($Commands){Set-Content "$Folder/$name.txt" $Commands -Encoding ascii;$flags+=" --run `"$Folder/$name.txt`""}
    if($Then){$at,$later=$Then;Set-Content "$Folder/$name-then.txt" $later -Encoding ascii;$flags+=" --then $at `"$Folder/$name-then.txt`""}
    if($Clicks){$flags+=" --ui-test --clicks `"$Clicks`""}
    Start-Run $name $aqua $Folder "--$Api --screenshot `"$Folder/$name`" --screenshot-frame $Frame $flags" "$Folder/Studio.log" "$Folder/$name.tga"
}
function Invoke-Aqua{Wait-Runs (Start-Aqua @args)}
# Checks and exports a project on the command line. Invoke-Build gives the report.
function Start-Build($project,$out,$more='--no-play',$report="$out.txt"){
    Start-Run "The export of $project" $aqua $EngineRoot "--build `"$project`" --out `"$out`" --report `"$report`" $more" $report
}
function Invoke-Build($project,$out,$more='--no-play'){
    Wait-Runs (Start-Build $project $out $more)
    Read-Text "$out.txt"
}
# An exported game in a folder of its own. It ends at the frame, which leaves picture.tga, or before that by itself.
function Start-Game($name,$program,$flags,$Frame=1000000,$Api='d3d11',$Folder="$root/$name"){
    $picture=if($Frame -lt 1000000){"$Folder/picture.tga"}
    Start-Run $name $program $Folder "--$Api --screenshot picture --screenshot-frame $Frame $flags" "$Folder/player-error.txt" $picture
}
# Builds .cpp files into a scripts file for AQUA, as BuildScripts.cmd does with those of the engine.
function Build-Scripts($out,$sources){
    @"
@echo off
call "${env:ProgramFiles(x86)}\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /LD /MD /O2 /EHsc /std:c++20 /DNDEBUG /MP /Fo"$root/" /I "$EngineRoot\Runtime\include" $(($sources | ForEach-Object {"`"$_`""}) -join ' ') /link "$EngineRoot/build/cmake/bgfx/AQUA.lib" /OUT:"$out" || exit /b 1
"@ | Set-Content "$root/make.cmd" -Encoding ascii
    cmd /c "`"$root/make.cmd`"" | Out-File "$root/make.log"
    if($LASTEXITCODE){throw "The scripts do not compile, see $root/make.log"}
}

# Levels and projects. Without a texture and a color an object is a gray box.
function Format-Object($name,$at='0 0 0',$size='1 1 1',$body=0,$Model='@box',$Turn='0 0 0',$Color='0.5 0.5 0.5',$Texture,$Mass=1,$Visible=1,$Cast=1,$Parent=-1,$Material,$Trigger=0){
    "`"$name`" `"$Model`" `"$Texture`" $at $Turn $size $Color 0 0.8 $body $Mass 0.5 0.2 $Visible $Cast $Parent `"`" `"`" `"`" `"`" 0 0 0 1 1 `"$Material`" `"`" 0 65535 $Trigger"
}
function Write-Level($file,$rows,$tail=@(),$Lamps=@()){
    New-Item (Split-Path $file) -ItemType Directory -Force | Out-Null
    $head="LEVEL9 $(@($rows).Count) 0.55 1 -0.4 3.4 60 1 $(@($Lamps).Count) 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 `"`""
    [IO.File]::WriteAllText($file,((@($head)+$Lamps+$rows+'ASSETS 0'+$tail) -join "`n")+"`n")
}
function Write-Project($folder,$level='Room',$name=$level){
    Remove-Item "$folder/*.aqua-proj"
    [IO.File]::WriteAllText("$folder/Game.aqua-proj","PROJECT1 `"$name`" `"Levels/$level.level`"`n")
}
function Write-Game($folder,$rows,$tail=@(),$level='Room',$name=$level,$Lamps=@()){
    Write-Level "$folder/Levels/$level.level" $rows $tail $Lamps
    Write-Project $folder $level $name
}

# Results.
function Read-Text($file){[IO.File]::ReadAllText($file).Replace("`r",'')}
function Read-Rows($file){Get-Content $file | ForEach-Object {,($_ -split ' ')}}
function Read-Poses($file){
    $all=@{}
    foreach($line in Get-Content $file){if($line -match '^"(.*)" (.*)$'){$all[$Matches[1]]=[double[]]($Matches[2] -split ' ')}}
    $all
}
# Throws if a file does not match all patterns, or matches one that it must not. ^ and $ are the ends of a line.
function Assert-File($file,$has,$lacks){
    $text=Read-Text $file
    foreach($part in $has){if($text -notmatch "(?m)$part"){Stop-Test "$file has no: $part"}}
    foreach($part in $lacks){if($text -match "(?m)$part"){Stop-Test "$file has: $($Matches[0])"}}
}
function Test-Near($a,$b,$by){[Math]::Abs([double]$a-[double]$b) -le $by}

Add-Type @'
using System; using System.IO;
public class Picture {
    byte[] b; int size, start; bool down;
    public int Width, Height;
    public Picture(string file) {
        b = File.ReadAllBytes(file); Width = b[12] | b[13] << 8; Height = b[14] | b[15] << 8;
        size = b[16] / 8; start = 18 + b[0]; down = (b[17] & 32) != 0;
        if (b[2] != 2 || b.Length < start + size * Width * Height) throw new Exception("Not a whole plain .tga file: " + file);
    }
    // Blue, green or red (0, 1, 2) of a pixel, from the top left.
    public int At(int x, int y, int color) { return b[start + ((down ? y : Height - 1 - y) * Width + x) * size + color]; }
    // The middle of a picture, or of a part of it, as high as the part and just as wide, in 48 x 48 squares of mean brightness.
    public static double[] Middle(string file) { var p = new Picture(file); return Middle(file, 0, 0, p.Width, p.Height); }
    public static double[] Middle(string file, int left, int top, int width, int height) {
        var p = new Picture(file); var r = new double[48 * 48]; int x0 = left + (width - height) / 2;
        for (int y = 0; y < 48; y++) for (int x = 0; x < 48; x++) {
            double sum = 0; int n = 0;
            for (int v = top + y * height / 48; v < top + (y + 1) * height / 48; v++)
                for (int u = x0 + x * height / 48; u < x0 + (x + 1) * height / 48; u++, n += 3)
                    sum += p.At(u, v, 0) + p.At(u, v, 1) + p.At(u, v, 2);
            r[y * 48 + x] = sum / n;
        }
        return r;
    }
    public static double Differ(double[] a, double[] b) { double s = 0; for (int i = 0; i < a.Length; i++) s += Math.Abs(a[i] - b[i]); return s / a.Length; }
    // Pixels that differ clearly between two pictures of the same size.
    public static int Changed(string one, string other, int left, int right, int top, int bottom) {
        Picture a = new Picture(one), b = new Picture(other); int count = 0;
        for (int y = top; y < bottom; y++) for (int x = left; x < right; x++) {
            int d = 0;
            for (int c = 0; c < 3; c++) d += Math.Abs(a.At(x, y, c) - b.At(x, y, c));
            if (d > 40) count++;
        }
        return count;
    }
    // Pixels in which one color (0 blue, 2 red) is bright, and more than 2.5 times each other color.
    public static int Mostly(string file, int color) {
        var p = new Picture(file); int count = 0;
        for (int y = 0; y < p.Height; y++) for (int x = 0; x < p.Width; x++) {
            int c = p.At(x, y, color);
            if (c > 110 && c > 2.5 * p.At(x, y, 1) && c > 2.5 * p.At(x, y, 2 - color)) count++;
        }
        return count;
    }
}
'@
