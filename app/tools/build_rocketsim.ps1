# Baut RocketSim als statische Bibliothek und kopiert Header + Lib +
# Lizenz nach Source\ThirdParty\RocketSim. Quelle muss der Commit
# c2baacb8f4b441dd8505e63c2aeb5a1679b60b02 sein (MIT, ZealanL) und die
# lokalen Patches enthalten (P12e Compound-Hitbox, P12l BoostPad nicht bei
# vollem Boost; Source\ThirdParty\RocketSim\patches). Arena im Originalmass
# (P13: Arena_EXTENT_X/Y 4096/5120, ARENA_HEIGHT 2048 - der fruehere
# P11-6/P11-7-Patch mit 1,15x ist zurueckgenommen).
# Benoetigt: CMake + Visual Studio 2022 (x64, C++20, Release, /MD).
# Die RocketSim-.cpp-Dateien werden NICHT kopiert - nur Header und die
# vorkompilierte RocketSim.lib.
param(
    [Parameter(Mandatory = $true)]
    [string]$RocketSimDir,
    [string]$OutputDir = ""
)
$ErrorActionPreference = "Stop"
$ExpectedCommit = "c2baacb8f4b441dd8505e63c2aeb5a1679b60b02"

if (-not (Test-Path (Join-Path $RocketSimDir "CMakeLists.txt"))) {
    Write-Host "ROCKETSIM BUILD FAIL: Kein RocketSim-Checkout in $RocketSimDir"; exit 1
}
$Head = (git -C $RocketSimDir rev-parse HEAD).Trim()
if ($Head -ne $ExpectedCommit) {
    Write-Host "ROCKETSIM BUILD FAIL: Erwarteter Commit $ExpectedCommit, gefunden $Head"; exit 1
}
# P13: Arena muss im Originalmass im Checkout stehen (Seitenwand-Ebene
# 4096, ARENA_EXTENT_Y 5120, Decke 2048). Der fruehere P11-6/P11-7-Patch
# (1,15x) darf NICHT mehr drin sein, sonst wuerde ein Neubau wieder die
# 4710,4-Lib liefern (unsichtbare Wand hinter der 4096-Sichtwand).
$RlConst = Join-Path $RocketSimDir "src\RLConst.h"
$RlText = if (Test-Path $RlConst) { Get-Content $RlConst -Raw } else { "" }
if ($RlText -match "ARENA_EXTENT_X\s*=\s*4096\.f\s*\*\s*1\.15f" -or $RlText -match "ARENA_HEIGHT\s*=\s*2048\.f\s*\*\s*1\.15f" -or $RlText -match "ARENA_EXTENT_Y\s*=\s*5120\.f\s*\*\s*1\.15f") {
    Write-Host "ROCKETSIM BUILD FAIL: Alter P11-6/P11-7-Patch (1,15x) steht noch in src\RLConst.h. Originalmass wiederherstellen: ARENA_EXTENT_X = 4096, ARENA_EXTENT_Y = 5120, ARENA_HEIGHT = 2048."
    exit 1
}
if ($RlText -notmatch "ARENA_EXTENT_X\s*=\s*4096\s*," -or $RlText -notmatch "ARENA_EXTENT_Y\s*=\s*5120\s*," -or $RlText -notmatch "ARENA_HEIGHT\s*=\s*2048\s*,") {
    Write-Host "ROCKETSIM BUILD FAIL: Originalmass fehlt in src\RLConst.h (erwartet ARENA_EXTENT_X = 4096, ARENA_EXTENT_Y = 5120, ARENA_HEIGHT = 2048)."
    exit 1
}
# P12e: Lokaler Patch (mehrteilige Compound-Hitbox im CarConfig) muss im
# Checkout stehen; sonst wuerde ein Neubau stillschweigend wieder die alte
# Ein-Box-Lib liefern.
$CarConfigHeader = Join-Path $RocketSimDir "src\Sim\Car\CarConfig\CarConfig.h"
$CarConfigText = if (Test-Path $CarConfigHeader) { Get-Content $CarConfigHeader -Raw } else { "" }
if ($CarConfigText -notmatch "numExtraHitboxes" -or $CarConfigText -notmatch "numHullPoints") {
    Write-Host "ROCKETSIM BUILD FAIL: P12e/P12g-Patch fehlt in src\Sim\Car\CarConfig\CarConfig.h (numExtraHitboxes/numHullPoints). Patch anwenden: git -C `"$RocketSimDir`" apply `"$PSScriptRoot\..\Source\ThirdParty\RocketSim\patches\P12e_CarConfig_compound_hitbox.patch`""
    exit 1
}
# P12l: Lokaler Patch (Pad wird bei vollem Boost nicht eingesammelt, wie RL und
# Legacy-Messstand) muss im Checkout stehen; sonst wuerde ein Neubau
# stillschweigend wieder den alten BoostPad-Stand liefern.
$BoostPadCpp = Join-Path $RocketSimDir "src\Sim\BoostPad\BoostPad.cpp"
$BoostPadText = if (Test-Path $BoostPadCpp) { Get-Content $BoostPadCpp -Raw } else { "" }
if ($BoostPadText -notmatch "BF-Patch P12l") {
    Write-Host "ROCKETSIM BUILD FAIL: P12l-Patch fehlt in src\Sim\BoostPad\BoostPad.cpp (BF-Patch P12l). Patch anwenden: git -C `"$RocketSimDir`" apply `"$PSScriptRoot\..\Source\ThirdParty\RocketSim\patches\P12l_BoostPad_fullboost.patch`""
    exit 1
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    Write-Host "ROCKETSIM BUILD FAIL: cmake fehlt"; exit 1
}

$App = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if (-not $OutputDir) { $OutputDir = Join-Path $App "Source\ThirdParty\RocketSim" }
$BuildDir = Join-Path $RocketSimDir "build"

# Explizit festschreiben: C++20, /EHsc und /MD (MultiThreadedDLL).
# CMAKE_MSVC_RUNTIME_LIBRARY setzt /MD, CMAKE_CXX_FLAGS setzt /EHsc;
# C++20 wird zusätzlich per Standard-Optionen erzwungen.
& cmake -S $RocketSimDir -B $BuildDir -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL `
    -DCMAKE_CXX_STANDARD=20 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_CXX_EXTENSIONS=OFF `
    -DCMAKE_CXX_FLAGS="/EHsc" -DCMAKE_C_FLAGS="/EHsc"
if ($LASTEXITCODE -ne 0) { Write-Host "ROCKETSIM BUILD FAIL: Konfiguration fehlgeschlagen"; exit 1 }
& cmake --build $BuildDir --config Release --target RocketSim
if ($LASTEXITCODE -ne 0) { Write-Host "ROCKETSIM BUILD FAIL: Build fehlgeschlagen"; exit 1 }

New-Item -ItemType Directory -Force -Path (Join-Path $OutputDir "lib\Win64\Release") | Out-Null
Get-ChildItem -Recurse -File $RocketSimDir -Filter *.h | ForEach-Object {
    $Rel = $_.FullName.Substring($RocketSimDir.Length + 1)
    $Target = Join-Path $OutputDir $Rel
    New-Item -ItemType Directory -Force -Path (Split-Path $Target -Parent) | Out-Null
    Copy-Item $_.FullName $Target -Force
}
Copy-Item (Join-Path $RocketSimDir "LICENSE") (Join-Path $OutputDir "LICENSE") -Force
# Bullet-Lizenz (zlib) aus dem Klon mitkopieren, falls vorhanden.
$BulletLicense = Join-Path $RocketSimDir "libsrc\bullet3-3.24\LICENSE.txt"
if (Test-Path $BulletLicense) {
    Copy-Item $BulletLicense (Join-Path $OutputDir "Bullet-LICENSE.txt") -Force
} else {
    Write-Warning "Bullet-Lizenz fehlt im Klon ($BulletLicense) - Bullet-LICENSE.txt nicht kopiert."
}
Copy-Item (Join-Path $BuildDir "Release\RocketSim.lib") (Join-Path $OutputDir "lib\Win64\Release\RocketSim.lib") -Force
Write-Host "ROCKETSIM BUILD PASS: $OutputDir (Commit $Head)"
