# Takes the files out of a game's data.pack: Unpack.ps1 <data.pack> <folder>. The format is in Runtime/src/pack.cpp.
param([Parameter(Mandatory)][string]$Pack,[Parameter(Mandatory)][string]$Folder)
$ErrorActionPreference='Stop'
$in=[IO.BinaryReader]::new([IO.File]::OpenRead((Resolve-Path $Pack)))
try{
    if([Text.Encoding]::ASCII.GetString($in.ReadBytes(8)) -ne 'AQUAPAK2'){throw "Not a pack: $Pack"}
    $files=for($left=$in.ReadInt64();$left -gt 0;$left--){
        [pscustomobject]@{name=[Text.Encoding]::UTF8.GetString($in.ReadBytes($in.ReadInt64()));at=$in.ReadInt64();stored=$in.ReadInt64();size=$in.ReadInt64()}
    }
    foreach($f in $files){
        if($f.name -match '(^|/)\.\.(/|$)|:|^/'){throw "Not a safe name: $($f.name)"}
        $to=Join-Path $Folder $f.name
        New-Item (Split-Path $to) -ItemType Directory -Force | Out-Null
        $in.BaseStream.Position=$f.at
        $bytes=$in.ReadBytes($f.stored)
        if($f.stored -ne $f.size){
            $whole=[IO.MemoryStream]::new()
            [IO.Compression.DeflateStream]::new([IO.MemoryStream]::new($bytes),[IO.Compression.CompressionMode]::Decompress).CopyTo($whole)
            $bytes=$whole.ToArray()
        }
        if($bytes.Length -ne $f.size){throw "Damaged: $($f.name)"}
        [IO.File]::WriteAllBytes($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($to),$bytes)
    }
}finally{$in.Close()}
