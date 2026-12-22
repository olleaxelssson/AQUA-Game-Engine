# Makes the icons of AQUA.exe and of .aqua and .aqua-proj files from the Cube Q logo. Run it again after the logo changes.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$engine=Split-Path $PSScriptRoot -Parent
$logo=[Drawing.Bitmap]::FromFile("$engine/Docs/Brand/Concepts/Cube.png")
$part=[Drawing.Rectangle]::new(355,165,664,641) # The mark without the words.
function New-Shape($points){$p=[Drawing.Drawing2D.GraphicsPath]::new();$p.AddPolygon([Drawing.PointF[]]$points);,$p}
function New-Picture($size,$kind){
    $b=[Drawing.Bitmap]::new($size,$size)
    $g=[Drawing.Graphics]::FromImage($b)
    $g.SmoothingMode='AntiAlias';$g.InterpolationMode='HighQualityBicubic';$g.PixelOffsetMode='HighQuality'
    $color=[Drawing.ColorTranslator]::FromHtml($(if($kind -eq 'Project'){'#63E1CF'}else{'#FFF8EA'}))
    $fill=[Drawing.SolidBrush]::new($color)
    if($kind -eq 'AQUA'){ # A tile with round corners.
        $r=$size*.36
        $p=[Drawing.Drawing2D.GraphicsPath]::new()
        $p.AddArc(0,0,$r,$r,180,90);$p.AddArc($size-$r,0,$r,$r,270,90);$p.AddArc($size-$r,$size-$r,$r,$r,0,90);$p.AddArc(0,$size-$r,$r,$r,90,90)
        $p.CloseFigure();$g.FillPath($fill,$p)
        $wide=$size*$(if($size -le 32){.76}else{.72});$middle=$size*.5
    }else{ # A sheet with a folded corner.
        $l=$size*.12;$e=$size*.88;$f=$size*.24
        $g.FillPath($fill,(New-Shape @([Drawing.PointF]::new($l,0),[Drawing.PointF]::new($e-$f,0),[Drawing.PointF]::new($e,$f),[Drawing.PointF]::new($e,$size),[Drawing.PointF]::new($l,$size))))
        $g.FillPath([Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(255,[int]($color.R*.62),[int]($color.G*.62),[int]($color.B*.62))),(New-Shape @([Drawing.PointF]::new($e-$f,0),[Drawing.PointF]::new($e,$f),[Drawing.PointF]::new($e-$f,$f))))
        $wide=$size*$(if($size -le 32){.62}else{.58});$middle=$size*.61
    }
    $x=$size*.5+$wide*.09 # The cube is in the center, and the tail of the Q goes out to the right.
    # The dark of the logo becomes the mark, and its light paper becomes clear.
    $m=[Drawing.Imaging.ColorMatrix]::new()
    $m.Matrix00=$m.Matrix11=$m.Matrix22=0;$m.Matrix33=0;$m.Matrix03=-1.06;$m.Matrix43=1.03
    $m.Matrix40=.035;$m.Matrix41=.09;$m.Matrix42=.1
    $a=[Drawing.Imaging.ImageAttributes]::new();$a.SetColorMatrix($m)
    $high=$wide*$part.Height/$part.Width
    # In steps of a half: one large step would lose the thin lines.
    $from=$logo;$area=$part
    while($area.Width -gt 2*$wide){
        $half=[Drawing.Bitmap]::new([int]($area.Width/2),[int]($area.Height/2))
        $h=[Drawing.Graphics]::FromImage($half);$h.InterpolationMode='HighQualityBilinear';$h.PixelOffsetMode='HighQuality'
        $h.DrawImage($from,[Drawing.Rectangle]::new(0,0,$half.Width,$half.Height),$area,'Pixel');$h.Dispose()
        $from=$half;$area=[Drawing.Rectangle]::new(0,0,$half.Width,$half.Height)
    }
    $to=[Drawing.PointF[]]@([Drawing.PointF]::new($x-$wide/2,$middle-$high/2),[Drawing.PointF]::new($x+$wide/2,$middle-$high/2),[Drawing.PointF]::new($x-$wide/2,$middle+$high/2))
    $g.DrawImage($from,$to,[Drawing.RectangleF]::new($area.X,$area.Y,$area.Width,$area.Height),'Pixel',$a)
    $g.Dispose();,$b
}
foreach($kind in 'AQUA','Launch','Project'){
    $list=@()
    foreach($size in 256,64,48,32,24,16){
        $b=New-Picture $size $kind
        $s=[IO.MemoryStream]::new()
        if($size -eq 256){$b.Save($s,'Png')}else{ # A bitmap from the bottom up, and an empty mask.
            $w=[IO.BinaryWriter]::new($s)
            $mask=[int]([math]::Ceiling($size/32)*4*$size)
            $w.Write(40);$w.Write($size);$w.Write($size*2);$w.Write([int16]1);$w.Write([int16]32);1..6|ForEach-Object{$w.Write(0)}
            for($y=$size-1;$y -ge 0;$y--){for($i=0;$i -lt $size;$i++){$w.Write($b.GetPixel($i,$y).ToArgb())}}
            $w.Write([byte[]]::new($mask));$w.Flush()
        }
        $list+=,@($size,$s.ToArray())
    }
    $out=[IO.BinaryWriter]::new([IO.File]::Create("$engine/Docs/Brand/$kind.ico"))
    $out.Write([int16]0);$out.Write([int16]1);$out.Write([int16]$list.Count)
    $at=6+16*$list.Count
    foreach($i in $list){$out.Write([byte]($i[0]%256));$out.Write([byte]($i[0]%256));$out.Write([int16]0);$out.Write([int16]1);$out.Write([int16]32);$out.Write($i[1].Length);$out.Write($at);$at+=$i[1].Length}
    foreach($i in $list){$out.Write([byte[]]$i[1])}
    $out.Close()
}
$logo.Dispose()
