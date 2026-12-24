# PwdTest: Host mit Passwort. Phase 1: Client mit falschem Passwort muss abgelehnt+kicken werden.
# Phase 2: frischer Client mit richtigem Passwort muss in die Lobby (Online=1, Lobby>=2).
# Voraussetzung: Editor-DLL gebaut (UnrealEditor-Cmd.exe mit -game).
param(
    [int]$Port = 7782,
    [string]$HostPw = "geheim",
    [string]$WrongPw = "falsch",
    [string]$OutDir = "$env:TEMP\opencode"
)

$ErrorActionPreference = "Stop"
$Editor = "C:\Users\manue\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Proj   = Join-Path $PSScriptRoot "..\Blechfussball.uproject"
$Proj   = (Resolve-Path $Proj).Path
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }
$hostLog    = Join-Path $OutDir "pwd_host.log"
$client1Log = Join-Path $OutDir "pwd_client_wrong.log"
$client2Log = Join-Path $OutDir "pwd_client_right.log"
Remove-Item $hostLog, $client1Log, $client2Log -ErrorAction SilentlyContinue

function Stop-Tree([System.Diagnostics.Process]$p) {
    if ($p -and -not $p.HasExited) {
        try { $p.Kill($true) } catch { try { $p.Kill() } catch {} }
        try { $p.WaitForExit(10000) | Out-Null } catch {}
    }
}

function Test-PortOpen([int]$p, [int]$pid_) {
    $udp = Get-NetUDPEndpoint -LocalPort $p -ErrorAction SilentlyContinue | Where-Object { $_.OwningProcess -eq $pid_ }
    if ($udp) { return $true }
    $line = & netstat -ano -p UDP 2>$null | Select-String ":\s*$p\s" | Select-Object -First 1
    return ($null -ne $line -and $line -match "\s$pid_$")
}

function Start-Client([string]$LogPath, [string]$Pw) {
    return Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
        "`"$Proj`"", "-game", "-autojoin", "-AutoJoinAddress=127.0.0.1", "-AutoJoinPort=$Port",
        "-AutoJoinPassword=$Pw", "-abslog=`"$LogPath`"", "-unattended", "-nopause"
    )
}

# --- Host mit Passwort starten ---
$hostProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autohost", "-AutoHostPort=$Port", "-AutoHostPassword=$HostPw",
    "-abslog=`"$hostLog`"", "-unattended", "-nopause"
)

$ready = $false
for ($i = 0; $i -lt 90; $i++) {
    Start-Sleep -Seconds 2
    if ($hostProc.HasExited) { break }
    if (Test-PortOpen $Port $hostProc.Id) { $ready = $true; break }
}
if (-not $ready) {
    Write-Host "PWDTEST FAIL: Host hat Port $Port nicht geoeffnet."
    if ($hostProc.HasExited) { Write-Host "Host-Prozess beendet (ExitCode $($hostProc.ExitCode))." }
    Stop-Tree $hostProc
    exit 1
}
Write-Host "Host lauscht auf UDP $Port mit Passwort. Phase 1: Client mit falschem Passwort..."

# --- Phase 1: falsches Passwort -> Ablehnung erwartet (Client endet selbst) ---
$c1 = Start-Client $client1Log $WrongPw
$exited = $c1.WaitForExit(300000)
if (-not $exited) { Stop-Tree $c1; Write-Host "PWDTEST FAIL: Client 1 liess sich nicht beenden (Timeout)."; Stop-Tree $hostProc; exit 1 }

# --- Phase 2: richtiges Passwort -> Beitritt erwartet (Lobby-Hold ~20 s, Fallback 180 s) ---
Write-Host "Phase 2: Client mit richtigem Passwort..."
$c2 = Start-Client $client2Log $HostPw
$exited2 = $c2.WaitForExit(300000)
if (-not $exited2) { Stop-Tree $c2; Write-Host "PWDTEST FAIL: Client 2 liess sich nicht beenden (Timeout)."; Stop-Tree $hostProc; exit 1 }

Start-Sleep -Seconds 3
Stop-Tree $hostProc

# --- Auswertung ---
$ok = $true
$hostTxt = if (Test-Path $hostLog)    { Get-Content $hostLog -Raw } else { "" }
$c1Txt   = if (Test-Path $client1Log) { Get-Content $client1Log -Raw } else { "" }
$c2Txt   = if (Test-Path $client2Log) { Get-Content $client2Log -Raw } else { "" }

if ($hostTxt -match "HostTest: Reject") { Write-Host "OK: Host hat den Beitritt mit falschem Passwort abgelehnt (HostTest: Reject)." }
else { Write-Host "FAIL: Keine Ablehnung im Host-Log."; $ok = $false }

if ($c1Txt -match "AutoTest Ende: Rejected=1") { Write-Host "OK: Client 1 meldet Rejected=1 und beendet sich." }
else { Write-Host "FAIL: Client 1 hat keine Ablehnung quittiert (AutoTest Ende: Rejected=1 fehlt)."; $ok = $false }

if ($c2Txt -match "AutoTest Ende:.*Online=1") { Write-Host "OK: Client 2 ist mit richtigem Passwort online." }
else { Write-Host "FAIL: Client 2 nicht als Online-Spieler bestaetigt."; $ok = $false }

if ($c2Txt -match "AutoTest Ende:.*Lobby=(\d+)") {
    $lobby = [int]$Matches[1]
    if ($lobby -ge 2) { Write-Host "OK: Client 2 sieht $lobby Spieler in der Lobby." }
    else { Write-Host "FAIL: Lobby zaehlt nur $lobby Spieler (erwartet >= 2)."; $ok = $false }
} else { Write-Host "FAIL: Keine Lobby-Zahl im Client-2-Log."; $ok = $false }

if ($ok) { Write-Host "PWDTEST PASS (Logs: $hostLog, $client1Log, $client2Log)"; exit 0 }
else { Write-Host "PWDTEST FAIL (Logs: $hostLog, $client1Log, $client2Log)"; exit 1 }