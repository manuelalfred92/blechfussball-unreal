# G3-Nachtrag 12: Feldmaske fuer das Bodenmaterial M_BFField erzeugen.
# T_FieldMask.png (RGBA, sRGB): RGB = Zielfarbe (Weiss / Team-Blau / Team-Orange),
#   A = Deckung. T_FieldStripe.png (Graustufen): helle Mähstreifen (1.0) = Aufhellung.
# Rechteck = Feld + 256 uu Saum: X -6144..6144, Y -4966.4..4966.4; 3 uu/px
# (4096 x 3311). Ausserhalb des Feldes transparent (Saum). Quelle der Masse:
# BFConfig (FieldHalfLength 5888, FieldHalfWidth 4710.4, GoalHalfWidth 1026.66825,
# Inset 160) und BFArena.cpp (Linienbreite 60, Torraum 1000, Ring 1230/1170, Punkt 90).
# Keine Fremddaten - eigene erzeugte Textur.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$outDir = Join-Path $PSScriptRoot 'out\g3'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$W = 4096; $H = 3311
$HalfX = 6144.0; $HalfY = 4966.4; $PPU = 3.0
$FHL = 5888.0; $FHW = 4710.4; $GHW = 1026.66825; $Inset = 160.0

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

# 1) Torraum-Fuellung (Teamfarbe): X 4888..5888 (Seite), Y +-1326.66825
$zoneY = $GHW + 300.0
FillRect $gm $blue (-$FHL) (-($FHL - 1000.0)) (-$zoneY) $zoneY
FillRect $gm $orange ($FHL - 1000.0) $FHL (-$zoneY) $zoneY

# 2) Weisse Linien (60 breit)
$lineInsetY = $FHW - $Inset   # 4550.4
# Mittellinie
FillRect $gm $white -30 30 (-$FHW) $FHW
# Rand-Stirnlinien (X = +-(FieldHalfLength - Inset) = +-5728)
FillRect $gm $white (-($FHL - $Inset) - 30) (-($FHL - $Inset) + 30) (-$lineInsetY) $lineInsetY
FillRect $gm $white (($FHL - $Inset) - 30) (($FHL - $Inset) + 30) (-$lineInsetY) $lineInsetY
# Torraum-Querlinien (X = +-(FieldHalfLength - 1000) = +-4888)
$xq = $FHL - 1000.0
FillRect $gm $white ($xq - 30) ($xq + 30) (-$zoneY) $zoneY
FillRect $gm $white (-$xq - 30) (-$xq + 30) (-$zoneY) $zoneY
# Torraum-Seitenlinien (X 4888..5888, Y = +-(GoalHalfWidth + 300))
foreach ($s in @(-1.0, 1.0)) {
    $xa = $s * ($FHL - 1000.0); $xb = $s * $FHL
    FillRect $gm $white $xa $xb ($zoneY - 30) ($zoneY + 30)
    FillRect $gm $white $xa $xb (-($zoneY + 30)) (-($zoneY - 30))
}
# Torlinie am Tormund (X = +-5888, Y +-(GoalHalfWidth - 10))
foreach ($s in @(-1.0, 1.0)) {
    $x = $s * $FHL
    FillRect $gm $white ($x - 30) ($x + 30) (-($GHW - 10)) ($GHW - 10)
}

# 3) Team-Seitenlinien (Y = +-(FieldHalfWidth - Inset) +-30, X -5728..0 blau / 0..5728 orange)
foreach ($sy in @(-1.0, 1.0)) {
    $y = $sy * $lineInsetY
    FillRect $gm $blue (-($FHL - $Inset)) 0 ($y - 30) ($y + 30)
    FillRect $gm $orange 0 ($FHL - $Inset) ($y - 30) ($y + 30)
}

# 4) Mittelkreis: weisser Ring 1170..1230 und Mittelpunkt r 90 (Flaeche innen bleibt Rasen)
$cx = ($HalfX) / $PPU          # 2048
$cy = ($HalfY) / $PPU          # 1655.4667
$ringPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 250, 250, 250), [single](60.0 / $PPU))
$ringPen.Alignment = [System.Drawing.Drawing2D.PenAlignment]::Center
$ringR = 1200.0 / $PPU         # 400 px; Pen 20 px -> 1170..1230 uu
$gm.DrawEllipse($ringPen, [single]($cx - $ringR), [single]($cy - $ringR), [single](2.0 * $ringR), [single](2.0 * $ringR))
$dotR = 90.0 / $PPU            # 30 px
$gm.FillEllipse($white, [single]($cx - $dotR), [single]($cy - $dotR), [single](2.0 * $dotR), [single](2.0 * $dotR))

$mask.Save((Join-Path $outDir 'T_FieldMask.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$gm.Dispose(); $mask.Dispose(); $ringPen.Dispose()

# 5) Mähstreifen (helle Streifen i = 0,2,4,6,8; Breite 1177.6 = 1024*1.15; ab -5888)
$stripe = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$gs = [System.Drawing.Graphics]::FromImage($stripe)
$gs.Clear([System.Drawing.Color]::Black)
$wbrush = MakeBrush 255 255 255 255
$sw = 1024.0 * 1.15
for ($i = 0; $i -lt 10; $i++) {
    if (($i % 2) -eq 0) {
        $x0 = -$FHL + $i * $sw
        FillRect $gs $wbrush $x0 ($x0 + $sw) (-$FHW) $FHW
    }
}
$stripe.Save((Join-Path $outDir 'T_FieldStripe.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$gs.Dispose(); $stripe.Dispose()

$f1 = Get-Item (Join-Path $outDir 'T_FieldMask.png')
$f2 = Get-Item (Join-Path $outDir 'T_FieldStripe.png')
Write-Host ("FELDMASKE OK: {0} ({1} Bytes), {2} ({3} Bytes), {4}x{5} px, {6} uu/px" -f $f1.Name, $f1.Length, $f2.Name, $f2.Length, $W, $H, $PPU)
