# Packt das Spiel als Windows-Shipping-Build und archiviert es nach dist\Win64.
# Nutzung: powershell -ExecutionPolicy Bypass -File package.ps1
# Benötigt: UE 5.9 Installation unter C:\Users\manue\Epic Games\UE_5.9
param(
    [string]$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\Blechfussball.uproject")).Path,
    [string]$ArchiveDir = (Join-Path (Resolve-Path (Join-Path $PSScriptRoot "..\..")) "dist\Win64"),
    [string]$Engine = "C:\Users\manue\Epic Games\UE_5.9"
)
$ErrorActionPreference = "Stop"
$UAT = Join-Path $Engine "Engine\Build\BatchFiles\RunUAT.bat"
if (-not (Test-Path $UAT)) { throw "RunUAT nicht gefunden: $UAT" }

Write-Host "Packaging Shipping-Build -> $ArchiveDir"
& $UAT BuildCookRun `
    -project="$Project" `
    -noP4 `
    -platform=Win64 `
    -clientconfig=Shipping `
    -build -cook -stage -pak -archive `
    -archivedirectory="$ArchiveDir"

if ($LASTEXITCODE -ne 0) { throw "BuildCookRun fehlgeschlagen (Exit $LASTEXITCODE)" }
Write-Host "Packaging OK: $ArchiveDir"