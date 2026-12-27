# gen_ball_user_embedded.ps1 - erzeugt Source\Blechfussball\BFBallUserData.h aus
# tools\art\out\bf_ball_user.obj (Generator: tools\art\convert_ball_user.py aus
# dem Nutzer-ZIP "Simple soccer football" von Smirnoff Alexander).
# Eingebettete Fallback-Kopie fuer ABFBallActor; eine vorhandene OBJ-Datei unter
# tools\art\out\ hat zur Laufzeit Vorrang. Nach Aenderungen an der OBJ-Quelle
# dieses Skript erneut ausfuehren.
$ErrorActionPreference = "Stop"
$Root = Split-Path (Split-Path $PSScriptRoot)
$Src = Join-Path $Root "tools\art\out\bf_ball_user.obj"
$Dst = Join-Path $Root "Source\Blechfussball\BFBallUserData.h"
if (-not (Test-Path $Src)) { Write-Host "FEHLER: $Src fehlt - zuerst tools\art\convert_ball_user.py ausfuehren"; exit 1 }
$Lines = Get-Content $Src -Encoding UTF8
$Q = [char]34
$Escaped = foreach ($Line in $Lines) {
    $Esc = $Line.Replace('\', '\\').Replace([string]$Q, '\' + [string]$Q)
    $Q + $Esc + '\r\n' + $Q + ','
}
$HeaderLines = @(
    "#pragma once",
    "// Generiert von tools\ue\gen_ball_user_embedded.ps1 aus tools\art\out\bf_ball_user.obj",
    "// (Generator: tools\art\convert_ball_user.py aus 'Simple soccer football',",
    "// Smirnoff Alexander, vom Nutzer bereitgestelltes ZIP - siehe CREDITS.md).",
    "// Eingebettete Fallback-Kopie fuer ABFBallActor; eine vorhandene OBJ-Datei hat",
    "// zur Laufzeit Vorrang. Nach Aenderungen an der OBJ-Quelle erneut ausfuehren.",
    '#include "CoreMinimal.h"',
    "",
    "static const char* BF_BALL_USER_OBJ_LINES[] = {"
)
$HeaderLines += $Escaped
$HeaderLines += @(
    "};",
    "",
    "inline FString BFBallUserObjText()",
    "{",
    "`tFString Result;",
    "`tfor (const char* Line : BF_BALL_USER_OBJ_LINES) Result += FString(UTF8_TO_TCHAR(Line));",
    "`treturn Result;",
    "}"
)
Set-Content -Path $Dst -Value ($HeaderLines -join "`r`n") -Encoding ASCII -NoNewline
Write-Host "OK: $Dst ($($Lines.Count) Zeilen aus $Src)"
