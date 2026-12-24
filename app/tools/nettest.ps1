# NetTest: Host + Client in getrennten Prozessen, Verbindung ueber 127.0.0.1 / UDP.
# Voraussetzung: Editor-DLL gebaut (UnrealEditor-Cmd.exe mit -game).
param(
    [int]$Port = 7778,
    [string]$OutDir = "$env:TEMP\opencode"
)

$ErrorActionPreference = "Stop"
$Editor = "C:\Users\manue\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Proj   = Join-Path $PSScriptRoot "..\Blechfussball.uproject"
$Proj   = (Resolve-Path $Proj).Path
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }
$hostLog   = Join-Path $OutDir "host.log"
$clientLog = Join-Path $OutDir "client.log"
Remove-Item $hostLog, $clientLog -ErrorAction SilentlyContinue

function Stop-Tree([System.Diagnostics.Process]$p) {
    if ($p -and -not $p.HasExited) {
        try { $p.Kill($true) } catch { try { $p.Kill() } catch {} }
        try { $p.WaitForExit(10000) | Out-Null } catch {}
    }
}

# --- Host starten (hoert nach dem Test per Kill auf, endet nicht von selbst) ---
# -nullrhi: kein Renderer (Headless-Test laeuft sonst ~1-10 fps und scheint zu haengen).
# -nosound: kein Audio-Device noetig.
$hostProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autohost", "-AutoHostPort=$Port",
    "-nullrhi", "-nosound",
    "-abslog=`"$hostLog`"", "-unattended", "-nopause"
)

function Test-PortOpen([int]$p, [int]$pid_) {
    $udp = Get-NetUDPEndpoint -LocalPort $p -ErrorAction SilentlyContinue | Where-Object { $_.OwningProcess -eq $pid_ }
    if ($udp) { return $true }
    # Fallback ueber netstat (zuverlaessiger fuer Fremd-/Child-Prozesse).
    $line = & netstat -ano -p UDP 2>$null | Select-String ":\s*$p\s" | Select-Object -First 1
    return ($null -ne $line -and $line -match "\s$pid_$")
}

# --- Warten, bis der Host lauscht (UDP-Port geoeffnet) ---
$ready = $false
for ($i = 0; $i -lt 90; $i++) {
    Start-Sleep -Seconds 2
    if ($hostProc.HasExited) { break }
    if (Test-PortOpen $Port $hostProc.Id) { $ready = $true; break }
}
if (-not $ready) {
    Write-Host "NETTEST FAIL: Host hat Port $Port nicht geoeffnet."
    if ($hostProc.HasExited) { Write-Host "Host-Prozess beendet (ExitCode $($hostProc.ExitCode))." }
    if (Test-Path $hostLog) { Write-Host "--- host.log (letztes Ende) ---"; Get-Content $hostLog -Tail 25 }
    Stop-Tree $hostProc
    exit 1
}
Write-Host "Host lauscht auf UDP $Port (PID $($hostProc.Id)). Starte Client..."

# --- Client joinen (endet selbst, sobald die Lobby fuellt; Zeit-Fallback nach 180 s Spielzeit) ---
$clientProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autojoin", "-AutoJoinAddress=127.0.0.1", "-AutoJoinPort=$Port",
    "-nullrhi", "-nosound",
    "-abslog=`"$clientLog`"", "-unattended", "-nopause"
)
$exited = $clientProc.WaitForExit(300000)
if (-not $exited) { Stop-Tree $clientProc; Write-Host "NETTEST FAIL: Client liess sich nicht beenden (Timeout)." ; Stop-Tree $hostProc; exit 1 }

Start-Sleep -Seconds 3   # Host soll noch eine Meldung mit Client im Lobby-Zaehler schreiben
Stop-Tree $hostProc

# --- Auswertung ---
$ok = $true
$clientTxt = if (Test-Path $clientLog) { Get-Content $clientLog -Raw } else { "" }
$hostTxt   = if (Test-Path $hostLog)   { Get-Content $hostLog -Raw } else { "" }

if ($clientTxt -match "AutoTest Ende:.*Online=1") { Write-Host "OK: Client ist online im Host-Spiel." }
else { Write-Host "FAIL: Client nicht als Online-Spieler bestaetigt."; $ok = $false }

if ($clientTxt -match "AutoTest Ende:.*Lobby=(\d+)") {
    $lobby = [int]$Matches[1]
    if ($lobby -ge 2) { Write-Host "OK: Client sieht $lobby Spieler in der Lobby." }
    else { Write-Host "FAIL: Lobby zaehlt nur $lobby Spieler (erwartet >= 2)."; $ok = $false }
} else { Write-Host "FAIL: Keine Lobby-Zahl im Client-Log."; $ok = $false }

# Der Lobby-Zaehler faellt nach Client-Ende wieder auf 1: alle HostTest-Zeilen
# pruefen und das Maximum verwenden, nicht nur die erste.
$hostLobbies = @([regex]::Matches($hostTxt, "HostTest:.*Lobby=(\d+)") | ForEach-Object { [int]$_.Groups[1].Value })
if ($hostLobbies.Count -gt 0) {
    $hostLobby = ($hostLobbies | Measure-Object -Maximum).Maximum
    if ($hostLobby -ge 2) { Write-Host "OK: Host sieht bis zu $hostLobby Spieler in der Lobby." }
    else { Write-Host "FAIL: Host zaehlt nur $hostLobby Spieler (erwartet >= 2)."; $ok = $false }
} else { Write-Host "WARN: Keine HostTest-Lobbymeldung im Host-Log (Client kam moeglichweise spaet)." }

if ($clientTxt -match "JoinLobby.*abgelehnt|Password") { Write-Host "WARN: Pruefe Passwort-Ablehnung im Client-Log manuell." }

# Regressionsschutz: Der Client darf keine Possess-Warnungen produzieren
# (Camera-Pawn wird auf Clients nur als ViewTarget gesetzt, nie possesset).
if ($clientTxt -match "Trying to possess|Possess function should only be used") {
    Write-Host "FAIL: Client-Log enthaelt Possess-Warnungen (erwartet: keine)."
    $ok = $false
} else { Write-Host "OK: Keine Possess-Warnungen im Client-Log." }

if ($ok) { Write-Host "NETTEST PASS (Logs: $hostLog, $clientLog)" ; exit 0 }
else { Write-Host "NETTEST FAIL (Logs: $hostLog, $clientLog)"; exit 1 }
