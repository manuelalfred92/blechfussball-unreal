# fetch_g2_textures.ps1 - G2: CC0-PBR-Texturen fuer Rasen und Metall
# (ambientCG, 2K-JPG) herunterladen und als Grass005_* / Metal038_* nach
# tools\art\out\g2_pbr\ legen. Idempotent: vorhandene Zips (>100 KB) werden
# wiederverwendet. Nur PowerShell-/.NET-Stdlib, keine Fremd-Abhaengigkeiten.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem

$OutDir = Join-Path (Join-Path $PSScriptRoot 'out') 'g2_pbr'
$ZipDir = Join-Path $OutDir '_zips'
$ExtractRoot = Join-Path $OutDir '_extract'
New-Item -ItemType Directory -Force -Path $ZipDir, $OutDir | Out-Null

# Id (ambientCG) -> Download-URL, Zip-Name, Praefix der Zielkopien
$Assets = @(
    @{ Id = 'Grass005';  Url = 'https://ambientcg.com/get?file=Grass005_2K-JPG.zip';  ZipName = 'Grass005_2K-JPG.zip';  OutPrefix = 'Grass005' },
    @{ Id = 'Metal038';  Url = 'https://ambientcg.com/get?file=Metal038_2K-JPG.zip';  ZipName = 'Metal038_2K-JPG.zip';  OutPrefix = 'Metal038' }
)
$Kinds = @('Color', 'NormalGL', 'Roughness')

foreach ($A in $Assets) {
    $ZipPath = Join-Path $ZipDir $A.ZipName
    if (-not (Test-Path $ZipPath) -or (Get-Item $ZipPath).Length -lt 100000) {
        Write-Host "Lade $($A.Id) ($($A.Url)) ..."
        Invoke-WebRequest -Uri $A.Url -OutFile $ZipPath -TimeoutSec 120
    }
    $ExtractDir = Join-Path $ExtractRoot $A.Id
    if (-not (Test-Path $ExtractDir)) {
        Expand-Archive -LiteralPath $ZipPath -DestinationPath $ExtractDir -Force
    }
    foreach ($K in $Kinds) {
        $Src = Join-Path $ExtractDir "$($A.Id)_2K-JPG_$K.jpg"
        if (-not (Test-Path $Src)) {
            throw "Fehlt im Zip: $Src"
        }
        $Dst = Join-Path $OutDir "$($A.OutPrefix)_$K.jpg"
        Copy-Item -LiteralPath $Src -Destination $Dst -Force
        Write-Host "OK $Dst ($((Get-Item $Dst).Length) Bytes)"
    }
}
Write-Host 'G2-PBR OK (Grass005, Metal038 - ambientCG CC0)'
