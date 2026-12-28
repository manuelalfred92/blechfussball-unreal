# Packt das Spiel als Shipping-Build und archiviert es nach dist\<Platform>.
# Nutzung: powershell -ExecutionPolicy Bypass -File package.ps1 [-Platform Win64|Linux]
# Benötigt: UE 5.9 Installation unter C:\Users\manue\Epic Games\UE_5.9.
# Linux braucht zusaetzlich die Engine-Komponente "Linux" (Engine\Binaries\Linux)
# und die Cross-Toolchain v26_clang-20.1.8-rockylinux8 unter
# Engine\Extras\ThirdPartyNotUE\SDKs\HostWin64\Linux_x64.
param(
    [string]$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\Blechfussball.uproject")).Path,
    [ValidateSet("Win64", "Linux")]
    [string]$Platform = "Win64",
    [string]$ArchiveDir = "",
    [string]$Engine = "C:\Users\manue\Epic Games\UE_5.9"
)
$ErrorActionPreference = "Stop"
if (-not $ArchiveDir) { $ArchiveDir = Join-Path (Resolve-Path (Join-Path $PSScriptRoot "..\..")) "dist\$Platform" }
$UAT = Join-Path $Engine "Engine\Build\BatchFiles\RunUAT.bat"
if (-not (Test-Path $UAT)) { throw "RunUAT nicht gefunden: $UAT" }

Write-Host "Packaging Shipping-Build ($Platform) -> $ArchiveDir"
& $UAT BuildCookRun `
    -project="$Project" `
    -noP4 `
    "-platform=$Platform" `
    -clientconfig=Shipping `
    -build -cook -stage -pak -archive `
    -archivedirectory="$ArchiveDir"

if ($LASTEXITCODE -ne 0) { throw "BuildCookRun fehlgeschlagen (Exit $LASTEXITCODE)" }
Write-Host "Packaging OK: $ArchiveDir"