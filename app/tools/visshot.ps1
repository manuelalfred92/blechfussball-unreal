# G0 - Grafik-Ausgangsmessung: Editor bauen, -autoshot-Lauf mit echtem
# Rendering, PNGs nach .ai\grafik\ kopieren, assetgate-Ausgabe ins Gate-Report.
# Die FPS-Messung ist nur indikativ, solange STRATA aktiv ist (STRATA belegt
# den Grafikspeicher) - das steht auch im Report.
param(
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"
$App      = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Proj     = Join-Path $App "Blechfussball.uproject"
$UE       = "C:\Users\manue\Epic Games\UE_5.9"
$Build    = Join-Path $UE "Engine\Build\BatchFiles\Build.bat"
$Editor   = Join-Path $UE "Engine\Binaries\Win64\UnrealEditor.exe"
$ShotSrc  = Join-Path $App "Saved\Screenshots"
$Grafik   = Join-Path $App ".ai\grafik"
$RunLog   = Join-Path $Grafik "autoshot.log"
$Report   = Join-Path $Grafik "G0_gate.md"
$AssetGate = Join-Path $App "tools\art\assetgate.ps1"

if (-not (Test-Path $Build))  { Write-Host "VISSHOT FAIL: Build.bat fehlt: $Build"; exit 1 }
if (-not (Test-Path $Editor)) { Write-Host "VISSHOT FAIL: UnrealEditor.exe fehlt: $Editor"; exit 1 }
if (-not (Test-Path $Grafik)) { New-Item -ItemType Directory -Path $Grafik -Force | Out-Null }
if (-not (Test-Path $ShotSrc)) { New-Item -ItemType Directory -Path $ShotSrc -Force | Out-Null }

if (-not $SkipBuild) {
    Write-Host "== Build BlechfussballEditor =="
    & $Build BlechfussballEditor Win64 Development "-Project=$Proj" -WaitMutex
    if ($LASTEXITCODE -ne 0) { Write-Host "VISSHOT FAIL: Build mit ExitCode $LASTEXITCODE."; exit 1 }
} else {
    Write-Host "== Build uebersprungen (-SkipBuild) =="
}

$RunStartUtc = (Get-Date).ToUniversalTime()
Remove-Item $RunLog -ErrorAction SilentlyContinue

Write-Host "== -autoshot-Lauf (echtes Rendering, kein -nullrhi) =="
# Nicht Start-Process -PassThru: in dieser Umgebung liefert es ein entkoppeltes
# Prozessobjekt (ExitCode bleibt leer, auch bei "cmd /c exit 7"). Die direkte
# .NET-API meldet ExitCode korrekt (geprueft mit cmd /c exit 7 -> 7).
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $Editor
$psi.Arguments = "`"$Proj`" -game -autoshot -physics=rocketsim -unattended -nopause `"-abslog=$RunLog`""
$psi.UseShellExecute = $false
$psi.CreateNoWindow = $false
$proc = [System.Diagnostics.Process]::Start($psi)
$exited = $proc.WaitForExit(180000)
if (-not $exited) {
    try { $proc.Kill($true) } catch { try { $proc.Kill() } catch {} }
    try { $null = $proc.WaitForExit(10000) } catch {}
    Write-Host "VISSHOT FAIL: -autoshot-Lauf liess sich nicht beenden (Timeout 180 s, Log: $RunLog)."
    exit 1
}
$EditorExit = $proc.ExitCode
Write-Host "Editor beendet (ExitCode $EditorExit, Log: $RunLog)."

$LogTxt = if (Test-Path $RunLog) { Get-Content $RunLog -Raw } else { "" }
$FpsMatches  = @([regex]::Matches($LogTxt, "BF FPSAVG\s+([0-9]+(?:\.[0-9]+)?)"))
# Pfade enthalten Leerzeichen (Projektpfad) -> bis Zeilenende erfassen, nicht \S+.
$ShotMatches = @([regex]::Matches($LogTxt, "BF SHOT[ \t]+([^\r\n]+)"))
$FpsLine = if ($FpsMatches.Count -gt 0) { "BF FPSAVG $($FpsMatches[0].Groups[1].Value)" } else { "" }
$ShotPaths = @($ShotMatches | ForEach-Object { $_.Groups[1].Value.Trim() } | Select-Object -Unique)
# Defensive: relative Pfade (z. B. alte Laeufe) relativ zu Engine\Binaries\Win64
# aufloesen, wie sie im Log erzeugt wurden.
$ShotPaths = @($ShotPaths | ForEach-Object {
    if ([IO.Path]::IsPathRooted($_) -or (Test-Path -LiteralPath $_)) { $_ }
    else {
        $cand = Join-Path (Join-Path $UE "Engine\Binaries\Win64") $_
        if (Test-Path -LiteralPath $cand) { (Resolve-Path -LiteralPath $cand).Path } else { $_ }
    }
})

$ok = $true
if ($EditorExit -ne 0) { Write-Host "VISSHOT WARN: Editor-ExitCode $EditorExit."; $ok = $false }
if ($FpsMatches.Count -ne 1) { Write-Host "VISSHOT FAIL: Erwartet genau eine BF FPSAVG-Zeile, gefunden: $($FpsMatches.Count)."; $ok = $false }
if ($ShotPaths.Count -lt 2)  { Write-Host "VISSHOT FAIL: Erwartet >= 2 BF SHOT-Zeilen, gefunden: $($ShotPaths.Count)."; $ok = $false }
$ValidShots = @()
foreach ($p in $ShotPaths) {
    if ((Test-Path $p) -and (Get-Item $p).Length -gt 0) {
        $ValidShots += $p
        Write-Host "OK: Shot vorhanden: $p ($((Get-Item $p).Length) Bytes)"
    } else {
        Write-Host "VISSHOT FAIL: BF SHOT-Pfad fehlt oder leer: $p"; $ok = $false
    }
}
if ($ValidShots.Count -lt 2) { $ok = $false }

# Kopien: G0_before_<datum>_<n>.png, n setzt auf dem hoechsten vorhandenen
# Suffix des Tages fort (fruehere Baseline-Laeufe werden nicht ueberschrieben).
$Copies = @()
if ($ValidShots.Count -ge 2) {
    $date = Get-Date -Format "yyyy-MM-dd"
    $next = 1
    Get-ChildItem $Grafik -Filter "G0_before_${date}_*.png" -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.BaseName -match "_(\d+)$" -and [int]$Matches[1] -ge $next) { $next = [int]$Matches[1] + 1 }
    }
    foreach ($p in $ValidShots) {
        $dest = Join-Path $Grafik ("G0_before_{0}_{1}.png" -f $date, $next)
        Copy-Item -LiteralPath $p -Destination $dest -Force
        $Copies += [pscustomobject]@{ Source = $p; Dest = $dest; Bytes = (Get-Item $dest).Length }
        Write-Host "OK: Kopiert: $dest"
        $next++
    }
}

# Source/License-Gate: volle Ausgabe in den Report, ExitCode entscheidet mit.
$prevEAP = $ErrorActionPreference
$ErrorActionPreference = "Continue"
$GateOutput = (& $AssetGate *>&1 | Out-String)
$GateExit = $LASTEXITCODE
$ErrorActionPreference = $prevEAP
if ($GateExit -ne 0) { Write-Host "VISSHOT FAIL: assetgate mit ExitCode $GateExit."; $ok = $false }

$Verdict = if ($ok) { "PASS" } else { "FAIL" }
$shotList = if ($Copies.Count -gt 0) {
    ($Copies | ForEach-Object { "- $($_.Dest) ($($_.Bytes) Bytes, Quelle: $($_.Source))" }) -join "`n"
} else { "- (keine Kopien)" }

$ReportText = @"
# G0 Gate - Grafik-Ausgangsmessung

- Datum/Uhrzeit: $(Get-Date -Format "yyyy-MM-dd HH:mm:ss")
- Ergebnis: $Verdict
- Hinweis: Ein FPS-Wert, der gemessen wurde, waehrend STRATA aktiv ist, ist nur indikativ (STRATA belegt den Grafikspeicher). Fuer einen gueltigen Wert STRATA vorher beenden.

## Befehle

````powershell
& "$Build" BlechfussballEditor Win64 Development "-Project=$Proj" -WaitMutex
& "$Editor" "$Proj" -game -autoshot -physics=rocketsim -unattended -nopause "-abslog=$RunLog"
& "$AssetGate"
````

## FPS

- Editor-ExitCode: $EditorExit
- BF FPSAVG-Zeilen im Log: $($FpsMatches.Count)
- ``$FpsLine``

## Screenshots

$shotList

- Quellordner: $ShotSrc
- Lauf-Log: $RunLog

## Source/License-Gate (tools\art\assetgate.ps1)

- ExitCode: $GateExit

````text
$GateOutput
````
"@
Set-Content -Path $Report -Value $ReportText -Encoding UTF8
Write-Host "Report geschrieben: $Report"

if ($ok) { Write-Host "VISSHOT PASS ($($ValidShots.Count) Shots, $FpsLine, Report: $Report)"; exit 0 }
Write-Host "VISSHOT FAIL (Report: $Report)"
exit 1
