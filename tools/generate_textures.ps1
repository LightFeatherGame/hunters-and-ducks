# Paints every UI art texture from scratch and writes uncompressed 32-bit TGA
# files plus PNG previews. Requires only Windows PowerShell + System.Drawing.
# Run: powershell -ExecutionPolicy Bypass -File tools/generate_textures.ps1
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$outDir = Join-Path $root 'assets\textures'
$previewDir = Join-Path $root 'docs\textures'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
New-Item -ItemType Directory -Force -Path $previewDir | Out-Null

function C([int]$r,[int]$g,[int]$b,[int]$a=255) {
    return [System.Drawing.Color]::FromArgb($a,$r,$g,$b)
}
function New-Canvas([int]$w,[int]$h,[double]$scale=1.0) {
    $bmp = New-Object System.Drawing.Bitmap([int]($w*$scale),[int]($h*$scale),[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.ScaleTransform([single]$scale,[single]$scale)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $g.Clear([System.Drawing.Color]::Transparent)
    return @{ Bitmap=$bmp; Graphics=$g }
}
function Save-Tga([System.Drawing.Bitmap]$bmp, [string]$name) {
    $w=$bmp.Width; $h=$bmp.Height
    $rect = New-Object System.Drawing.Rectangle(0,0,$w,$h)
    $fmt = [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    $data = $bmp.LockBits($rect,[System.Drawing.Imaging.ImageLockMode]::ReadOnly,$fmt)
    $stride=$data.Stride
    $src = New-Object byte[] ($stride*$h)
    [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0,$src,0,$src.Length)
    $bmp.UnlockBits($data)
    $out = New-Object byte[] (18 + $w*$h*4)
    $out[2]=2; $out[12]=[byte]($w -band 255); $out[13]=[byte](($w -shr 8) -band 255)
    $out[14]=[byte]($h -band 255); $out[15]=[byte](($h -shr 8) -band 255)
    $out[16]=32; $out[17]=0x28
    $p=18
    for($y=0;$y -lt $h;$y++) {
        for($x=0;$x -lt $w;$x++) {
            $s=$y*$stride+$x*4
            $out[$p]=$src[$s]; $out[$p+1]=$src[$s+1]; $out[$p+2]=$src[$s+2]; $out[$p+3]=$src[$s+3]
            $p+=4
        }
    }
    [System.IO.File]::WriteAllBytes((Join-Path $outDir ($name+'.tga')),$out)
    $bmp.Save((Join-Path $previewDir ($name+'.png')),[System.Drawing.Imaging.ImageFormat]::Png)
}
function Poly([System.Drawing.Graphics]$g,[System.Drawing.PointF[]]$pts,[System.Drawing.Brush]$brush) {
    $g.FillPolygon($brush,$pts)
}
function Line([System.Drawing.Graphics]$g,[System.Drawing.Pen]$pen,[float]$x0,[float]$y0,[float]$x1,[float]$y1) {
    $g.DrawLine($pen,$x0,$y0,$x1,$y1)
}

# ---------------------------------------------------------------------------
# 1. ui_paper.tga - warm archival paper tooth (tiled by stretching under glass)
# ---------------------------------------------------------------------------
$c = New-Canvas 1024 1024
$g=$c.Graphics; $bmp=$c.Bitmap
$rng = New-Object System.Random(19870412)
# LockBits keeps the 1-megapixel tooth pattern fast to regenerate.
$rect = New-Object System.Drawing.Rectangle(0,0,1024,1024)
$data = $bmp.LockBits($rect,[System.Drawing.Imaging.ImageLockMode]::WriteOnly,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$row = New-Object byte[] $data.Stride
for($y=0;$y -lt 1024;$y++) {
    for($x=0;$x -lt 1024;$x++) {
        $n = ($rng.Next(0,63)-31)*0.42
        $fiber = 9*[Math]::Sin($x*0.0305 + $y*0.0085) + 7*[Math]::Sin($y*0.0365 - $x*0.0105)
        $v=[int]([Math]::Max(0,[Math]::Min(255, 201+$n+$fiber)))
        $a=[int]([Math]::Max(0,[Math]::Min(72, 25+$n*0.65+$fiber*0.4)))
        $o=$x*4; $row[$o]=[byte][int]([Math]::Max(0,[Math]::Min(255,$v-22))); $row[$o+1]=[byte][int]([Math]::Max(0,[Math]::Min(255,$v-7))); $row[$o+2]=[byte]$v; $row[$o+3]=[byte]$a
    }
    [System.Runtime.InteropServices.Marshal]::Copy($row,0,[IntPtr]($data.Scan0.ToInt64()+$y*$data.Stride),$data.Stride)
}
$bmp.UnlockBits($data)
# Fine pressed fibers baked at the final texture resolution.
for($i=0;$i -lt 520;$i++) {
    $x=$rng.Next(0,1024); $y=$rng.Next(0,1024); $len=$rng.Next(9,36); $ang=$rng.NextDouble()*3.14
    $pen=New-Object System.Drawing.Pen((C 238 222 188 28),0.7)
    Line $g $pen $x $y ($x+[Math]::Cos($ang)*$len) ($y+[Math]::Sin($ang)*$len)
    $pen.Dispose()
}
$g.Dispose(); Save-Tga $bmp 'ui_paper'; $bmp.Dispose()

# ---------------------------------------------------------------------------
# 2. ui_vignette.tga - deep fjord vignette for every screen
# ---------------------------------------------------------------------------
$c = New-Canvas 1024 1024; $bmp=$c.Bitmap
$rect = New-Object System.Drawing.Rectangle(0,0,1024,1024)
$data = $bmp.LockBits($rect,[System.Drawing.Imaging.ImageLockMode]::WriteOnly,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$row = New-Object byte[] $data.Stride
for($y=0;$y -lt 1024;$y++) {
    for($x=0;$x -lt 1024;$x++) {
        $dx=($x+0.5)/1024*2-1; $dy=($y+0.5)/1024*2-1
        $d=[Math]::Sqrt($dx*$dx+$dy*$dy)
        $t=[Math]::Max(0,[Math]::Min(1,($d-0.18)/1.08))
        $t=$t*$t*(3-2*$t)
        $grain=($rng.Next(0,9)-4)
        $a=[int]([Math]::Max(0,[Math]::Min(170,$t*132+$grain*$t)))
        $o=$x*4; $row[$o]=16; $row[$o+1]=12; $row[$o+2]=2; $row[$o+3]=[byte]$a
    }
    [System.Runtime.InteropServices.Marshal]::Copy($row,0,[IntPtr]($data.Scan0.ToInt64()+$y*$data.Stride),$data.Stride)
}
$bmp.UnlockBits($data)
$c.Graphics.Dispose(); Save-Tga $bmp 'ui_vignette'; $bmp.Dispose()

# ---------------------------------------------------------------------------
# 3. ui_compass.tga - brass field compass
# ---------------------------------------------------------------------------
$c = New-Canvas 256 256 2.0; $g=$c.Graphics; $bmp=$c.Bitmap
$gold=C 237 184 91 255; $gold2=C 150 99 43 255; $ink=C 13 40 41 255; $ivory=C 250 235 199 255
$b=New-Object System.Drawing.SolidBrush((C 13 37 39 210)); $g.FillEllipse($b,20,20,216,216); $b.Dispose()
foreach($rr in @(@(118,4,$gold),@(108,2,$gold2),@(92,1,(C 237 184 91 105)),@(70,1,(C 237 184 91 60)))) {
    $pen=New-Object System.Drawing.Pen($rr[2],$rr[1]); $r=$rr[0]
    $g.DrawEllipse($pen,128-$r,128-$r,$r*2,$r*2); $pen.Dispose()
}
for($i=0;$i -lt 36;$i++) {
    $a=$i/36*2*[Math]::PI; $r0=if($i%9 -eq 0){96}elseif($i%3 -eq 0){101}else{105}; $r1=113
    $pen=New-Object System.Drawing.Pen($(if($i%9 -eq 0){$ivory}else{$gold}),$(if($i%9 -eq 0){3}else{1.2}))
    Line $g $pen (128+[Math]::Cos($a)*$r0) (128+[Math]::Sin($a)*$r0) (128+[Math]::Cos($a)*$r1) (128+[Math]::Sin($a)*$r1); $pen.Dispose()
}
$star=@(
    @(128,46),@(138,114),@(190,58),@(149,122),@(222,128),@(150,135),@(190,198),@(138,143),
    @(128,218),@(118,143),@(66,198),@(107,135),@(34,128),@(106,122),@(66,58),@(118,114)
)
$sg=@(); $sgd=@()
for($i=0;$i -lt $star.Count;$i++){ $sg += New-Object System.Drawing.PointF($star[$i][0],$star[$i][1]); $sgd += New-Object System.Drawing.PointF((256-$star[$i][0]),(256-$star[$i][1])) }
$br=New-Object System.Drawing.SolidBrush($ink); Poly $g $sg $br; Poly $g $sgd $br; $br.Dispose()
$br=New-Object System.Drawing.SolidBrush($gold)
foreach($tri in @(@(@(128,46),@(128,128),@(107,135)),@(@(190,58),@(128,128),@(149,122)),@(@(128,218),@(128,128),@(149,135)),@(@(66,198),@(128,128),@(107,135)),@(@(34,128),@(128,128),@(106,122)),@(@(222,128),@(128,128),@(150,135)))) {
    $pts=@(); foreach($p in $tri){$pts+=New-Object System.Drawing.PointF($p[0],$p[1])}; Poly $g $pts $br
}; $br.Dispose()
$br=New-Object System.Drawing.SolidBrush($gold); $g.FillEllipse($br,116,116,24,24); $br.Dispose()
$br=New-Object System.Drawing.SolidBrush($ink); $g.FillEllipse($br,122,122,12,12); $br.Dispose()
$font=New-Object System.Drawing.Font('Georgia',19,[System.Drawing.FontStyle]::Bold)
$sf=New-Object System.Drawing.StringFormat; $sf.Alignment='Center'; $sf.LineAlignment='Center'
$g.DrawString('N',$font,(New-Object System.Drawing.SolidBrush($ivory)),128,24,$sf)
$g.DrawString('E',$font,(New-Object System.Drawing.SolidBrush($gold)),230,128,$sf)
$g.DrawString('S',$font,(New-Object System.Drawing.SolidBrush($gold)),128,232,$sf)
$g.DrawString('W',$font,(New-Object System.Drawing.SolidBrush($gold)),26,128,$sf)
$font.Dispose(); $sf.Dispose(); $g.Dispose(); Save-Tga $bmp 'ui_compass'; $bmp.Dispose()

# ---------------------------------------------------------------------------
# 4. ui_shell.tga - glossy red 12-gauge cartridge for HUD
# ---------------------------------------------------------------------------
$c = New-Canvas 128 256 2.0; $g=$c.Graphics; $bmp=$c.Bitmap
$hull=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(24,28,80,178)),(C 156 26 19 255),(C 35 15 17 255),0)
$blend=New-Object System.Drawing.Drawing2D.ColorBlend(4); $blend.Colors=@((C 38 12 15 255),(C 163 29 19 255),(C 104 18 17 255),(C 38 13 16 255)); $blend.Positions=@(0,0.33,0.66,1.0); $hull.InterpolationColors=$blend
$path=New-Object System.Drawing.Drawing2D.GraphicsPath
$path.AddArc(24,14,80,36,180,180); $path.AddLine(104,32,104,202); $path.AddLine(24,202,24,32); $path.CloseFigure(); $g.FillPath($hull,$path)
$hull.Dispose(); $path.Dispose()
$pen=New-Object System.Drawing.Pen((C 23 10 13 235),3); $g.DrawEllipse($pen,24,14,80,36); $pen.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 255 165 118 95)); $g.FillRectangle($br,37,41,8,145); $br.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 255 224 192 55)); $g.FillRectangle($br,49,40,3,150); $br.Dispose()
$brass=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(22,193,84,44)),(C 255 226 131 255),(C 116 75 32 255),0)
$blend=New-Object System.Drawing.Drawing2D.ColorBlend(4); $blend.Colors=@((C 113 69 29 255),(C 255 224 119 255),(C 180 123 53 255),(C 85 51 27 255)); $blend.Positions=@(0,0.28,0.6,1.0); $brass.InterpolationColors=$blend
$g.FillRectangle($brass,22,193,84,39); $brass.Dispose()
$rim=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(18,225,92,22)),(C 255 229 145 255),(C 97 61 29 255),90)
$g.FillEllipse($rim,18,213,92,32); $rim.Dispose()
$pen=New-Object System.Drawing.Pen((C 88 54 23 255),3); $g.DrawEllipse($pen,22,215,84,25); $pen.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 255 243 183 150)); $g.FillEllipse($br,34,222,47,6); $br.Dispose()
$font=New-Object System.Drawing.Font('Georgia',11,[System.Drawing.FontStyle]::Bold)
$g.DrawString('12',$font,(New-Object System.Drawing.SolidBrush((C 255 228 173 220))),48,91); $font.Dispose()
$g.Dispose(); Save-Tga $bmp 'ui_shell'; $bmp.Dispose()

# ---------------------------------------------------------------------------
# 5. ui_feather.tga - long golden pheasant feather ornament
# ---------------------------------------------------------------------------
$c = New-Canvas 384 192 2.0; $g=$c.Graphics; $bmp=$c.Bitmap
$vane=New-Object System.Drawing.Drawing2D.GraphicsPath
$vane.StartFigure(); $vane.AddBezier(24,158,88,64,208,12,354,48)
$vane.AddBezier(354,48,312,66,265,96,232,121)
$vane.AddBezier(232,121,274,110,316,101,354,48)
$vane.CloseFigure()
$fg=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(20,20,350,150)),(C 122 62 21 205),(C 246 190 88 185),24)
$g.FillPath($fg,$vane); $fg.Dispose()
$pen=New-Object System.Drawing.Pen((C 255 224 143 135),2); $g.DrawPath($pen,$vane); $pen.Dispose(); $vane.Dispose()
# Barbs sweep from the shaft toward the silhouette edge.
for($i=1;$i -le 17;$i++) {
    $t=$i/19.0; $sx=28+[Math]::Pow($t,0.86)*286; $sy=154-[Math]::Pow($t,0.74)*100
    $al=[int](92*(1-$t*0.35)); $pen=New-Object System.Drawing.Pen((C 255 226 153 $al),1.15)
    Line $g $pen $sx $sy ($sx+14+$t*26) ($sy-23-$t*8); Line $g $pen $sx $sy ($sx+26+$t*36) ($sy-10+$t*17); $pen.Dispose()
}
$shaft=New-Object System.Drawing.Pen((C 255 238 188 235),3.2); $shaft.StartCap='Round'; $shaft.EndCap='Round'
$g.DrawBezier($shaft,18,171,90,118,219,67,350,48); $shaft.Dispose()
$pen=New-Object System.Drawing.Pen((C 255 240 197 210),2); $g.DrawBezier($pen,18,171,50,150,79,128,96,111); $pen.Dispose()
$g.Dispose(); Save-Tga $bmp 'ui_feather'; $bmp.Dispose()

# ---------------------------------------------------------------------------
# 6. ui_emblem.tga - painted Silver Lake field-club medallion
# ---------------------------------------------------------------------------
$c = New-Canvas 640 640 2.0; $g=$c.Graphics; $bmp=$c.Bitmap
$cx=320; $cy=320
# Outer brass rim and forest-green enamel rings.
$br=New-Object System.Drawing.SolidBrush((C 12 35 35 255)); $g.FillEllipse($br,22,22,596,596); $br.Dispose()
$pen=New-Object System.Drawing.Pen((C 227 166 72 255),12); $g.DrawEllipse($pen,29,29,582,582); $pen.Dispose()
$pen=New-Object System.Drawing.Pen((C 255 216 135 195),2); $g.DrawEllipse($pen,45,45,550,550); $pen.Dispose()
$pen=New-Object System.Drawing.Pen((C 118 79 37 255),5); $g.DrawEllipse($pen,57,57,526,526); $pen.Dispose()
# Inner sunset gradient clipped to a circle.
$clip=New-Object System.Drawing.Drawing2D.GraphicsPath; $clip.AddEllipse(86,86,468,468); $g.SetClip($clip)
$sky=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(86,86,468,468)),(C 14 47 57 255),(C 237 151 67 255),90)
$col=New-Object System.Drawing.Drawing2D.ColorBlend(5); $col.Colors=@((C 10 39 49 255),(C 25 72 77 255),(C 89 108 93 255),(C 210 138 76 255),(C 247 183 89 255)); $col.Positions=@(0,0.35,0.62,0.82,1.0); $sky.InterpolationColors=$col
$g.FillRectangle($sky,86,86,468,468); $sky.Dispose()
# Sun halo and disc.
$br=New-Object System.Drawing.SolidBrush((C 255 213 126 38)); $g.FillEllipse($br,350,284,190,190); $br.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 255 215 132 68)); $g.FillEllipse($br,377,311,136,136); $br.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 255 211 112 255)); $g.FillEllipse($br,397,331,96,96); $br.Dispose()
# Far and near mountain silhouettes.
Poly $g @((New-Object System.Drawing.PointF(82,425)),(New-Object System.Drawing.PointF(168,354)),(New-Object System.Drawing.PointF(228,390)),(New-Object System.Drawing.PointF(304,341)),(New-Object System.Drawing.PointF(384,399)),(New-Object System.Drawing.PointF(458,352)),(New-Object System.Drawing.PointF(558,420)),(New-Object System.Drawing.PointF(558,520)),(New-Object System.Drawing.PointF(82,520))) (New-Object System.Drawing.SolidBrush((C 42 77 77 255)))
Poly $g @((New-Object System.Drawing.PointF(82,463)),(New-Object System.Drawing.PointF(151,421)),(New-Object System.Drawing.PointF(227,447)),(New-Object System.Drawing.PointF(298,407)),(New-Object System.Drawing.PointF(374,450)),(New-Object System.Drawing.PointF(464,407)),(New-Object System.Drawing.PointF(558,456)),(New-Object System.Drawing.PointF(558,554)),(New-Object System.Drawing.PointF(82,554))) (New-Object System.Drawing.SolidBrush((C 17 52 57 255)))
# Lake sheen.
$water=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(82,468,476,120)),(C 33 92 96 255),(C 7 35 43 255),90)
$g.FillRectangle($water,82,466,476,130); $water.Dispose()
for($i=0;$i -lt 12;$i++) {
    $yy=478+$i*8; $ww=110-$i*5; $xx=451-($i%3)*12-($i*3)
    $pen=New-Object System.Drawing.Pen((C 244 193 112 $([int](100-$i*5))),2.0); Line $g $pen $xx $yy ($xx+$ww) $yy; $pen.Dispose()
}
# Reeds and lily pads at the bottom corners.
foreach($side in @(@(126,1),@(518,-1))) {
    $bx=$side[0]; $dir=$side[1]
    for($r=0;$r -lt 8;$r++) {
        $x=$bx+$dir*$r*13; $top=358+$r*8+(($r*17)%29); $bend=$dir*(12+$r*2)
        $pen=New-Object System.Drawing.Pen((C $(42+($r*3)) $(77+($r*2)) 47 235),4)
        $g.DrawBezier($pen,$x,535,$x+$bend*0.2,455,$x+$bend*0.8,$top+32,$x+$bend,$top); $pen.Dispose()
        if($r%2 -eq 0) { $tipPen=New-Object System.Drawing.Pen((C 90 56 30 255),12); $tipPen.StartCap='Round'; $tipPen.EndCap='Round'; Line $g $tipPen ($x+$bend*0.86) ($top+20) ($x+$bend) $top; $tipPen.Dispose() }
    }
}
foreach($lily in @(@(132,505,24),@(176,525,18),@(504,518,25),@(464,492,16))) {
    $br=New-Object System.Drawing.SolidBrush((C 48 104 72 255)); $g.FillEllipse($br,($lily[0]-$lily[2]),($lily[1]-$lily[2]*0.42),($lily[2]*2),($lily[2]*0.84)); $br.Dispose()
}
# Flying mallard: far wing raised, near wing swept down, crisp neck and bill.
$wingPath=New-Object System.Drawing.Drawing2D.GraphicsPath
$wingPath.AddBezier(284,331,297,266,351,189,418,151)
$wingPath.AddLine(412,172); $wingPath.AddLine(452,166); $wingPath.AddLine(421,195)
$wingPath.AddLine(463,205); $wingPath.AddLine(423,224); $wingPath.AddLine(451,244)
$wingPath.AddLine(405,253); $wingPath.AddLine(414,278); $wingPath.AddLine(365,288)
$wingPath.AddLine(332,326); $wingPath.AddLine(302,344); $wingPath.CloseFigure()
$wf=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(280,145,190,210)),(C 102 67 39 255),(C 238 203 139 255),45)
$g.FillPath($wf,$wingPath); $wf.Dispose()
$pen=New-Object System.Drawing.Pen((C 49 37 29 230),4); $g.DrawPath($pen,$wingPath); $pen.Dispose(); $wingPath.Dispose()
# Raised wing feather accents and blue speculum.
foreach($ft in @(@(289,325,370,184,391,165),@(304,317,397,205,418,194),@(318,310,405,230,425,226),@(327,307,401,253,409,257))) {
    $pen=New-Object System.Drawing.Pen((C 250 222 166 190),3); $g.DrawBezier($pen,$ft[0],$ft[1],($ft[0]+32),($ft[1]-31),($ft[2]-15),($ft[3]+13),$ft[2],$ft[3]); $pen.Dispose()
}
Poly $g @((New-Object System.Drawing.PointF(294,313)),(New-Object System.Drawing.PointF(330,269)),(New-Object System.Drawing.PointF(355,282)),(New-Object System.Drawing.PointF(323,324))) (New-Object System.Drawing.SolidBrush((C 43 95 183 255)))
$pen=New-Object System.Drawing.Pen((C 225 229 219 230),4); Line $g $pen 302 309 332 283; $pen.Dispose()
# Near wing sweeping down-left, with cream coverts.
$near=New-Object System.Drawing.Drawing2D.GraphicsPath
$near.AddBezier(272,331,235,347,169,380,140,439); $near.AddLine(179,421); $near.AddLine(169,451); $near.AddLine(208,419)
$near.AddLine(209,451); $near.AddLine(242,409); $near.AddLine(256,430); $near.AddLine(280,378); $near.AddLine(300,346); $near.CloseFigure()
$ng=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(140,332,160,124)),(C 67 46 34 255),(C 190 146 88 255),60)
$g.FillPath($ng,$near); $ng.Dispose(); $pen=New-Object System.Drawing.Pen((C 42 33 28 225),4); $g.DrawPath($pen,$near); $pen.Dispose(); $near.Dispose()
$pen=New-Object System.Drawing.Pen((C 242 211 154 180),2.5); $g.DrawBezier($pen,266,349,231,381,194,409,171,428); $pen.Dispose()
# Body, trailing tail and orange feet.
$state=$g.Save(); $g.TranslateTransform(302,324); $g.RotateTransform(-17)
$bb=New-Object System.Drawing.SolidBrush((C 188 140 80 255)); $g.FillEllipse($bb,-102,-43,207,92); $bb.Dispose()
$belly=New-Object System.Drawing.SolidBrush((C 225 192 127 235)); $g.FillEllipse($belly,-89,2,158,41); $belly.Dispose()
Poly $g @((New-Object System.Drawing.PointF(-89,-25)),(New-Object System.Drawing.PointF(-140,-18)),(New-Object System.Drawing.PointF(-112,-4)),(New-Object System.Drawing.PointF(-145,6)),(New-Object System.Drawing.PointF(-91,31))) (New-Object System.Drawing.SolidBrush((C 85 61 43 255)))
$g.Restore($state)
foreach($foot in @(@(224,347,191,365),@(233,357,201,380))) {
    $pen=New-Object System.Drawing.Pen((C 224 126 48 255),9); $pen.StartCap='Round'; $pen.EndCap='Round'; Line $g $pen $foot[0] $foot[1] $foot[2] $foot[3]; $pen.Dispose()
    $pen=New-Object System.Drawing.Pen((C 224 126 48 255),5); Line $g $pen $foot[2] $foot[3] ($foot[2]-15) ($foot[3]+2); Line $g $pen $foot[2] $foot[3] ($foot[2]+1) ($foot[3]+11); $pen.Dispose()
}
# Green neck and head.
$neck=New-Object System.Drawing.Pen((C 24 94 66 255),37); $neck.StartCap='Round'; $neck.EndCap='Round'
$g.DrawBezier($neck,366,316,383,302,392,291,414,286); $neck.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 20 103 69 255)); $g.FillEllipse($br,398,260,60,54); $br.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 32 130 82 230)); $g.FillEllipse($br,411,264,34,20); $br.Dispose()
# White collar and speculum highlight.
$pen=New-Object System.Drawing.Pen((C 249 237 207 255),8); Line $g $pen 386 307 398 323; $pen.Dispose()
Poly $g @((New-Object System.Drawing.PointF(452,278)),(New-Object System.Drawing.PointF(505,284)),(New-Object System.Drawing.PointF(493,300)),(New-Object System.Drawing.PointF(454,298))) (New-Object System.Drawing.SolidBrush((C 244 171 49 255)))
$pen=New-Object System.Drawing.Pen((C 107 65 25 240),2); Line $g $pen 458 291 493 294; $pen.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 7 13 15 255)); $g.FillEllipse($br,434,276,10,10); $br.Dispose()
$br=New-Object System.Drawing.SolidBrush((C 255 244 203 255)); $g.FillEllipse($br,436,277,4,4); $br.Dispose()
$g.ResetClip()
# Ring lettering and dots.
$pen=New-Object System.Drawing.Pen((C 227 166 72 185),2); $g.DrawEllipse($pen,72,72,496,496); $pen.Dispose()
$font=New-Object System.Drawing.Font('Georgia',24,[System.Drawing.FontStyle]::Bold)
$sf=New-Object System.Drawing.StringFormat; $sf.Alignment='Center'; $sf.LineAlignment='Center'
$g.DrawString('SILVER LAKE',$font,(New-Object System.Drawing.SolidBrush((C 251 222 157 255))),320,579,$sf)
$font2=New-Object System.Drawing.Font('Georgia',13,[System.Drawing.FontStyle]::Bold)
$g.DrawString('FIELD CLUB  -  EST. 1987',$font2,(New-Object System.Drawing.SolidBrush((C 213 167 92 245))),320,84,$sf)
for($i=0;$i -lt 12;$i++) {
    $a=($i+0.5)/12*2*[Math]::PI; $x=320+[Math]::Cos($a)*252; $y=320+[Math]::Sin($a)*252
    if($y -lt 115 -or $y -gt 548) { continue }
    $br=New-Object System.Drawing.SolidBrush((C 239 186 92 235)); $g.FillEllipse($br,$x-3.5,$y-3.5,7,7); $br.Dispose()
}
$font.Dispose(); $font2.Dispose(); $sf.Dispose(); $g.Dispose(); Save-Tga $bmp 'ui_emblem'; $bmp.Dispose()

$index=@()
Get-ChildItem -Path $outDir -Filter *.tga | Sort-Object Name | ForEach-Object {
    $index += [pscustomobject]@{ file=$_.Name; bytes=$_.Length; width=0; height=0 }
}
foreach($row in $index) {
    $h=[System.IO.File]::ReadAllBytes((Join-Path $outDir $row.file))
    $row.width=$h[12]+$h[13]*256; $row.height=$h[14]+$h[15]*256
}
$index | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $outDir 'manifest.json')
$index | Format-Table -AutoSize
