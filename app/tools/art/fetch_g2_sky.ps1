# fetch_g2_sky.ps1 - G2: CC0-HDRI "Kloppenheim 05 (Pure Sky)" (Poly Haven)
# als 2K-Radiance-HDR nach tools\art\out\g2_sky\ laden. Idempotent: eine
# vorhandene Datei (> 1 MB) wird wiederverwendet.
$ErrorActionPreference = 'Stop'

$OutDir = Join-Path (Join-Path $PSScriptRoot 'out') 'g2_sky'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$File = 'kloppenheim_05_puresky_2k.hdr'
$Url  = 'https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/kloppenheim_05_puresky_2k.hdr'
$Dst  = Join-Path $OutDir $File
if (-not (Test-Path $Dst) -or (Get-Item $Dst).Length -lt 1000000) {
    Write-Host "Lade $File ($Url) ..."
    Invoke-WebRequest -Uri $Url -OutFile $Dst -TimeoutSec 120
}
Write-Host "OK $Dst ($((Get-Item $Dst).Length) Bytes) - Poly Haven CC0, Kloppenheim 05 (Pure Sky)"
