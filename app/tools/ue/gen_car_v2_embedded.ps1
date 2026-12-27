# gen_car_v2_embedded.ps1 - erzeugt Source\Blechfussball\BFCarV2Data.h aus
# tools\art\out\bf_car_v2.obj (generiert von tools\art\gen_car_v2.py).
# Die eingebettete Kopie ist nur der Fallback, falls die OBJ-Datei zur
# Laufzeit nicht gefunden wird (z. B. paketierter Build); eine vorhandene
# Datei unter tools\art\out\ hat Vorrang. Nach Aenderungen an der OBJ-
# Quelle dieses Skript erneut ausfuehren.
# Eine Zeile pro Stringliteral, weil MSVC Einzel-Literale begrenzt (C2026).
$ErrorActionPreference = "Stop"
$Root = Split-Path (Split-Path $PSScriptRoot)
$Src = Join-Path $Root "tools\art\out\bf_car_v2.obj"
$Dst = Join-Path $Root "Source\Blechfussball\BFCarV2Data.h"
if (-not (Test-Path $Src)) { Write-Host "FEHLER: $Src fehlt - zuerst tools\art\gen_car_v2.py ausfuehren"; exit 1 }
$Lines = Get-Content $Src -Encoding UTF8
$Q = [char]34
$Escaped = foreach ($Line in $Lines) {
    $Esc = $Line.Replace('\', '\\').Replace([string]$Q, '\' + [string]$Q)
    $Q + $Esc + '\r\n' + $Q + ','
}
$HeaderLines = @(
    "#pragma once",
    "// Generiert von tools\ue\gen_car_v2_embedded.ps1 aus tools\art\out\bf_car_v2.obj",
    "// (Generator: tools\art\gen_car_v2.py, Eigen-Erzeugnis, keine fremden Assets).",
    "// Eingebettete Fallback-Kopie fuer BFCarActor; eine vorhandene OBJ-Datei hat zur",
    "// Laufzeit Vorrang. Nach Aenderungen an der OBJ-Quelle dieses Skript erneut ausfuehren.",
    '#include "CoreMinimal.h"',
    "",
    "static const char* BF_CAR_V2_OBJ_LINES[] = {"
)
$HeaderLines += $Escaped
$HeaderLines += @(
    "};",
    "",
    "inline FString BFCarV2ObjText()",
    "{",
    "`tFString Result;",
    "`tfor (const char* Line : BF_CAR_V2_OBJ_LINES) Result += FString(UTF8_TO_TCHAR(Line));",
    "`treturn Result;",
    "}"
)
Set-Content -Path $Dst -Value ($HeaderLines -join "`r`n") -Encoding ASCII -NoNewline
Write-Host "OK: $Dst ($($Lines.Count) Zeilen aus $Src)"
