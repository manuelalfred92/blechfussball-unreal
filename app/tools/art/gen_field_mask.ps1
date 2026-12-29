# G3-Nachtrag 12: Feldmaske fuer das Bodenmaterial M_BFField erzeugen.
# T_FieldMask.png (RGBA, sRGB): nur die beiden Torraum-Fuellungen (blau links, orange rechts),
#   A = Deckung. T_FieldLed.png (RGBA, sRGB): RGB = LED-Farbe, A = 255 auf den Linien, sonst 0
#   (eingelassene LED-Streifen in Teamfarben). T_FieldStripe.png (Graustufen):
#   helle Mähstreifen (1.0) = Aufhellung.
# Rechteck = Feld + 256 uu Saum: X -5376..5376, Y -4352..4352; 3 uu/px
# (3584 x 2901). Ausserhalb des Feldes transparent (Saum). Quelle der Masse:
# BFConfig (P13 Originalmass: FieldHalfLength 5120, FieldHalfWidth 4096,
# GoalHalfWidth 892.755, Inset 160) und BFArena.cpp (Linienbreite 60,
# Torraum 1000, Ring 1230/1170, Punkt 90).
# Keine Fremddaten - eigene erzeugte Textur.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$outDir = Join-Path $PSScriptRoot 'out\g3'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$W = 3584; $H = 2901
$HalfX = 5376.0; $HalfY = 4352.0; $PPU = 3.0
$FHL = 5120.0; $FHW = 4096.0; $GHW = 892.755; $Inset = 160.0

function RX([double]$x) { return [int][math]::Round(($x + $HalfX) / $PPU) }
function RY([double]$y) { return [int][math]::Round(($y + $HalfY) / $PPU) }

function MakeBrush([int]$r, [int]$g, [int]$b, [int]$a) {
    return New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb($a, $r, $g, $b))
}

function FillRect($gr, $brush, [double]$x0, [double]$x1, [double]$y0, [double]$y1) {
    if ($x0 -gt $x1) { $t = $x0; $x0 = $x1; $x1 = $t }
    if ($y0 -gt $y1) { $t = $y0; $y0 = $y1; $y1 = $t }
    $l = RX $x0; $t2 = RY $y0; $r = RX $x1; $b = RY $y1
    $w = [math]::Max(1, $r - $l); $h = [math]::Max(1, $b - $t2)
    $gr.FillRectangle($brush, $l, $t2, $w, $h)
}

# sRGB-Aequivalente der bisherigen Linearfarben:
#   BlueField (0.02,0.10,0.42) -> (39,89,173); OrangeField (0.55,0.18,0.012) -> (196,118,28);
#   WhiteCol (0.95) -> (250,250,250).
$white = MakeBrush 250 250 250 255
$blue = MakeBrush 39 89 173 255
$orange = MakeBrush 196 118 28 255

$mask = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gm = [System.Drawing.Graphics]::FromImage($mask)
$gm.Clear([System.Drawing.Color]::FromArgb(0, 0, 0, 0))
$gm.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias

# 1) Torraum-Fuellung (Teamfarbe): X 4120..5120 (Seite), Y +-1192.755
$zoneY = $GHW + 300.0
FillRect $gm $blue (-$FHL) (-($FHL - 1000.0)) (-$zoneY) $zoneY
FillRect $gm $orange ($FHL - 1000.0) $FHL (-$zoneY) $zoneY

$mask.Save((Join-Path $outDir 'T_FieldMask.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$gm.Dispose(); $mask.Dispose()

# 2) LED-Linien: eingelassene LED-Streifen in Teamfarben (links/-X blau, rechts/+X orange).
#    RGB = LED-Farbe, A = 255 auf den Linien, sonst 0 (transparent).
$ledBlue = MakeBrush 25 50 255 255
$ledOrange = MakeBrush 255 56 10 255

$led = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gl = [System.Drawing.Graphics]::FromImage($led)
$gl.Clear([System.Drawing.Color]::FromArgb(0, 0, 0, 0))
$gl.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias

$lineInsetY = $FHW - $Inset   # 3936.0
# Mittellinie (60 breit)
FillRect $gl $ledBlue (-30) 0 (-$FHW) $FHW
FillRect $gl $ledOrange 0 30 (-$FHW) $FHW
# Rand-Stirnlinien (X = +-(FieldHalfLength - Inset) = +-4960, Y = +-(FieldHalfWidth - Inset))
FillRect $gl $ledBlue (-($FHL - $Inset) - 30) (-($FHL - $Inset) + 30) (-$lineInsetY) $lineInsetY
FillRect $gl $ledOrange (($FHL - $Inset) - 30) (($FHL - $Inset) + 30) (-$lineInsetY) $lineInsetY
# Torraum-Querlinien (X = +-(FieldHalfLength - 1000) = +-4120)
$xq = $FHL - 1000.0
FillRect $gl $ledBlue (-$xq - 30) (-$xq + 30) (-$zoneY - 30) ($zoneY + 30)
FillRect $gl $ledOrange ($xq - 30) ($xq + 30) (-$zoneY - 30) ($zoneY + 30)
# Torraum-Seitenlinien (X 4120..5120, Y = +-(GoalHalfWidth + 300))
foreach ($s in @(-1.0, 1.0)) {
    $brush = if ($s -lt 0) { $ledBlue } else { $ledOrange }
    $xa = $s * ($FHL - 1000.0); $xb = $s * $FHL
    FillRect $gl $brush $xa $xb ($zoneY - 30) ($zoneY + 30)
    FillRect $gl $brush $xa $xb (-($zoneY + 30)) (-($zoneY - 30))
}
# Torlinie am Tormund (X = +-5120, Y +-GoalHalfWidth; P14: Toroeffnung exakt)
foreach ($s in @(-1.0, 1.0)) {
    $brush = if ($s -lt 0) { $ledBlue } else { $ledOrange }
    $x = $s * $FHL
    FillRect $gl $brush ($x - 30) ($x + 30) (-$GHW) $GHW
}
# Team-Seitenlinien (Y = +-(FieldHalfWidth - Inset) +-30, X -4960..0 blau / 0..4960 orange)
foreach ($sy in @(-1.0, 1.0)) {
    $y = $sy * $lineInsetY
    FillRect $gl $ledBlue (-($FHL - $Inset)) 0 ($y - 30) ($y + 30)
    FillRect $gl $ledOrange 0 ($FHL - $Inset) ($y - 30) ($y + 30)
}
# Mittelkreis: Ring (Radius 1200, Breite 60) und Mittelpunkt r 90
$cx = ($HalfX) / $PPU          # 2048
$cy = ($HalfY) / $PPU          # 1655.4667
$ringR = 1200.0 / $PPU         # 400 px; Pen 20 px -> 1170..1230 uu
$ledBluePen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 25, 50, 255), [single](60.0 / $PPU))
$ledBluePen.Alignment = [System.Drawing.Drawing2D.PenAlignment]::Center
$ledOrangePen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 255, 56, 10), [single](60.0 / $PPU))
$ledOrangePen.Alignment = [System.Drawing.Drawing2D.PenAlignment]::Center
$gl.DrawArc($ledBluePen, [single]($cx - $ringR), [single]($cy - $ringR), [single](2.0 * $ringR), [single](2.0 * $ringR), 90, 180)
$gl.DrawArc($ledOrangePen, [single]($cx - $ringR), [single]($cy - $ringR), [single](2.0 * $ringR), [single](2.0 * $ringR), 270, 180)
$gl.FillPie($ledBlue, [single]($cx - 30), [single]($cy - 30), 60, 60, 90, 180)
$gl.FillPie($ledOrange, [single]($cx - 30), [single]($cy - 30), 60, 60, 270, 180)

$led.Save((Join-Path $outDir 'T_FieldLed.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$ledBluePen.Dispose(); $ledOrangePen.Dispose(); $gl.Dispose(); $led.Dispose()

# 5) Mähstreifen (helle Streifen i = 0,2,4,6,8; Breite 1024; ab -5120)
$stripe = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$gs = [System.Drawing.Graphics]::FromImage($stripe)
$gs.Clear([System.Drawing.Color]::Black)
$wbrush = MakeBrush 255 255 255 255
$sw = 1024.0
for ($i = 0; $i -lt 10; $i++) {
    if (($i % 2) -eq 0) {
        $x0 = -$FHL + $i * $sw
        FillRect $gs $wbrush $x0 ($x0 + $sw) (-$FHW) $FHW
    }
}
$stripe.Save((Join-Path $outDir 'T_FieldStripe.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$gs.Dispose(); $stripe.Dispose()

$f1 = Get-Item (Join-Path $outDir 'T_FieldMask.png')
$f2 = Get-Item (Join-Path $outDir 'T_FieldLed.png')
$f3 = Get-Item (Join-Path $outDir 'T_FieldStripe.png')
Write-Host ("FELDMASKE OK: {0} ({1} Bytes), {2} ({3} Bytes), {4} ({5} Bytes), {6}x{7} px, {8} uu/px" -f $f1.Name, $f1.Length, $f2.Name, $f2.Length, $f3.Name, $f3.Length, $W, $H, $PPU)
