# fetch_g2_sky.ps1 - G2/L9: CC0-HDRI "Kloppenheim 05 (Pure Sky)" (Poly Haven)
# als 8K-Radiance-HDR nach tools\art\out\g2_sky\ laden. Idempotent: eine
# vorhandene Datei (> 50 MB) wird wiederverwendet.
# L9 (30.12.2026): 2K -> 8K (8192x4096; Import ergibt 4096er-Wuerfelkanten).
$ErrorActionPreference = 'Stop'

$OutDir = Join-Path (Join-Path $PSScriptRoot 'out') 'g2_sky'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$File = 'kloppenheim_05_puresky_8k.hdr'
$Url  = 'https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/8k/kloppenheim_05_puresky_8k.hdr'
$Dst  = Join-Path $OutDir $File
if (-not (Test-Path $Dst) -or (Get-Item $Dst).Length -lt 50000000) {
    Write-Host "Lade $File ($Url) ..."
    Invoke-WebRequest -Uri $Url -OutFile $Dst -TimeoutSec 600
}
Write-Host "OK $Dst ($((Get-Item $Dst).Length) Bytes) - Poly Haven CC0, Kloppenheim 05 (Pure Sky)"
