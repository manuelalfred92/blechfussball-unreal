# gen_goal_net_embedded.ps1 - erzeugt Source\Blechfussball\BFGoalNetData.h aus
# tools\art\out\bf_goal_net.obj (Generator: tools\art\gen_goal_net.py, G3).
# Eingebettete Fallback-Kopie fuer BFArena (Tornetz); eine vorhandene OBJ-Datei
# unter tools\art\out\ hat zur Laufzeit Vorrang. Nach Aenderungen an der
# OBJ-Quelle dieses Skript erneut ausfuehren.
$ErrorActionPreference = "Stop"
$Root = Split-Path (Split-Path $PSScriptRoot)
$Src = Join-Path $Root "tools\art\out\bf_goal_net.obj"
$Dst = Join-Path $Root "Source\Blechfussball\BFGoalNetData.h"
if (-not (Test-Path $Src)) { Write-Host "FEHLER: $Src fehlt - zuerst tools\art\gen_goal_net.py ausfuehren"; exit 1 }
$Lines = Get-Content $Src -Encoding UTF8
$Q = [char]34
$Escaped = foreach ($Line in $Lines) {
    $Esc = $Line.Replace('\', '\\').Replace([string]$Q, '\' + [string]$Q)
    $Q + $Esc + '\r\n' + $Q + ','
}
$HeaderLines = @(
    "#pragma once",
    "// Generiert von tools\ue\gen_goal_net_embedded.ps1 aus tools\art\out\bf_goal_net.obj",
    "// (Generator: tools\art\gen_goal_net.py, eigenes Tornetz, G3).",
    "// Eingebettete Fallback-Kopie fuer BFArena; eine vorhandene OBJ-Datei hat",
    "// zur Laufzeit Vorrang. Nach Aenderungen an der OBJ-Quelle erneut ausfuehren.",
    '#include "CoreMinimal.h"',
    "",
    "static const char* BF_GOAL_NET_OBJ_LINES[] = {"
)
$HeaderLines += $Escaped
$HeaderLines += @(
    "};",
    "",
    "inline FString BFGoalNetObjText()",
    "{",
    "`tFString Result;",
    "`tfor (const char* Line : BF_GOAL_NET_OBJ_LINES) Result += FString(UTF8_TO_TCHAR(Line));",
    "`treturn Result;",
    "}"
)
Set-Content -Path $Dst -Value ($HeaderLines -join "`r`n") -Encoding ASCII -NoNewline
Write-Host "OK: $Dst ($($Lines.Count) Zeilen aus $Src)"
