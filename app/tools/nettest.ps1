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

$ok = $true
# --- Phase 2 (P7a-8): Client mit alter ProtocolVersion muss abgelehnt werden ---
$rejectLog = Join-Path $OutDir "client-reject.log"
Remove-Item $rejectLog -ErrorAction SilentlyContinue
$rejectProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autojoin", "-AutoJoinAddress=127.0.0.1", "-AutoJoinPort=$Port",
    "-AutoJoinProtocolVersion=1",
    "-nullrhi", "-nosound",
    "-abslog=`"$rejectLog`"", "-unattended", "-nopause"
)
$rejectExited = $rejectProc.WaitForExit(180000)
if (-not $rejectExited) { Stop-Tree $rejectProc; Write-Host "NETTEST FAIL: Altversions-Client liess sich nicht beenden (Timeout)." ; Stop-Tree $hostProc; exit 1 }
$rejectTxt = if (Test-Path $rejectLog) { Get-Content $rejectLog -Raw } else { "" }
$hostNow = if (Test-Path $hostLog) { Get-Content $hostLog -Raw } else { "" }
if ($hostNow -match "Reject.*Reason=ProtocolVersion") {
    Write-Host "OK: Host hat Altversions-Client abgelehnt (Reason=ProtocolVersion)."
} else {
    Write-Host "FAIL: Host-Log enthaelt keine ProtocolVersion-Ablehnung."; $ok = $false
}
if ($rejectTxt -match "AutoTest Ende: Rejected=1") { Write-Host "OK: Altversions-Client meldet Rejected=1." }
else { Write-Host "FAIL: Altversions-Client meldet keine Ablehnung (Log: $rejectLog)."; $ok = $false }
# P9 (P7b-Review Fund 6): Client muss den Ablehnungsgrund "Protokollversion" nennen.
if ($rejectTxt -match "JoinRejected:.*Protokollversion") { Write-Host "OK: Altversions-Client meldet Grund 'Protokollversion'." }
else { Write-Host "FAIL: Altversions-Client-Log enthaelt keine Protokollversion-Meldung (Log: $rejectLog)."; $ok = $false }
# P7a-1: Nach Ablehnung muss die Host-Lobby wieder auf 1 fallen (letzte HostTest-Zeile).
$hostLobbies2 = @([regex]::Matches($hostNow, "HostTest:.*Lobby=(\d+)") | ForEach-Object { [int]$_.Groups[1].Value })
if ($hostLobbies2.Count -gt 0 -and $hostLobbies2[-1] -le 1) { Write-Host "OK: Host-Lobby nach Ablehnung wieder <= 1." }
else { Write-Host "FAIL: Host-Lobby nach Ablehnung nicht <= 1 (letzte: $($hostLobbies2[-1]))."; $ok = $false }

# --- Phase 3 (P7b): Match starten, Input-Empfang und SimRot-Replikation ---
# Neuer Host mit -netmatch (der erste Host hatte das Flag nicht und startete kein Match).
Stop-Tree $hostProc
$nmHostLog = Join-Path $OutDir "host-netmatch.log"
Remove-Item $nmHostLog -ErrorAction SilentlyContinue
$hostProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autohost", "-netmatch", "-AutoHostPort=$Port",
    "-nullrhi", "-nosound",
    "-abslog=`"$nmHostLog`"", "-unattended", "-nopause"
)
$nmHostReady = $false
for ($i = 0; $i -lt 90; $i++) {
    Start-Sleep -Seconds 2
    if ($hostProc.HasExited) { break }
    if (Test-PortOpen $Port $hostProc.Id) { $nmHostReady = $true; break }
}
if (-not $nmHostReady) { Write-Host "NETTEST FAIL: NetMatch-Host hat Port $Port nicht geoeffnet."; Stop-Tree $hostProc; exit 1 }
$nmLog = Join-Path $OutDir "client-netmatch.log"
Remove-Item $nmLog -ErrorAction SilentlyContinue
$nmProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autojoin", "-netmatch", "-AutoJoinAddress=127.0.0.1", "-AutoJoinPort=$Port",
    "-nullrhi", "-nosound",
    "-abslog=`"$nmLog`"", "-unattended", "-nopause"
)
$nmExited = $nmProc.WaitForExit(300000)
if (-not $nmExited) { Stop-Tree $nmProc; Write-Host "NETTEST FAIL: NetMatch-Client liess sich nicht beenden (Timeout)."; Stop-Tree $hostProc; exit 1 }
Start-Sleep -Seconds 2
$nmTxt = if (Test-Path $nmLog) { Get-Content $nmLog -Raw } else { "" }
$hostTxt3 = if (Test-Path $nmHostLog) { Get-Content $nmHostLog -Raw } else { "" }
if ($hostTxt3 -match "NetInputTest: Pitch=0\.10 Yaw=0\.50 Roll=0\.90") {
    Write-Host "OK: Host hat distinctive Client-Input empfangen (Pitch/Yaw/Roll)."
} else { Write-Host "FAIL: Host-Log enthaelt keine NetInputTest-Zeile."; $ok = $false }
if ($nmTxt -match "NetMatch Ende:.*Online=1") { Write-Host "OK: NetMatch-Client hat Match erreicht." }
else { Write-Host "FAIL: NetMatch-Client meldet kein Match-Ende (Log: $nmLog)."; $ok = $false }
if ($nmTxt -match "SimRotChanged=1") { Write-Host "OK: Client sieht geaenderte replizierte SimRot." }
else { Write-Host "FAIL: Client meldet keine SimRot-Aenderung (Log: $nmLog)."; $ok = $false }
# P9 (P7b-Review Fund 6): 3D-Nachweis - |Fwd.Z| der replizierten SimRot muss > 0,2 werden.
if ($nmTxt -match "FwdZ3D=1") { Write-Host "OK: NetMatch-Client-SimRot neigt sich in 3D (|Fwd.Z| > 0,2)." }
else { Write-Host "FAIL: NetMatch-Client meldet keinen 3D-Nachweis (Log: $nmLog)."; $ok = $false }
# P10j: Netzmessung (reine Diagnose-Logs, Protokoll unveraendert): Senderate
# und Sendeabstand des Clients, Empfangsrate, Anwendungsverzoegerung,
# Eingabealter, kurze Jump-Pulse (80 ms) und Powerslide-Halten am Host.
if ($nmTxt -match "SendRate=([0-9.]+) MaxSendGap=([0-9.]+)") {
    $sendRate = [double]$Matches[1]
    $sendGap = [double]$Matches[2]
    if ($sendRate -ge 55 -and $sendRate -le 65) { Write-Host "OK: Client sendet Eingaben mit $sendRate /s (60 Hz, kein 50-ms-Raster)." }
    else { Write-Host "FAIL: Client-Senderate $sendRate /s ausserhalb 55..65."; $ok = $false }
    if ($sendGap -le 50) { Write-Host "OK: Groesster Client-Sendeabstand $sendGap ms <= 50 ms." }
    else { Write-Host "FAIL: Groesster Client-Sendeabstand $sendGap ms > 50 ms."; $ok = $false }
} else { Write-Host "FAIL: NetMatch-Client-Log enthaelt keine Senderate (Log: $nmLog)."; $ok = $false }
$hostStatLines = @([regex]::Matches($hostTxt3, "NetInputStats: Slot=1 [^\r\n]+"))
if ($hostStatLines.Count -gt 0) {
    $stat = $hostStatLines[-1].Value
    Write-Host "INFO: Host letzte NetInputStats: $stat"
    $recv = 0; $rate = 0.0; $gap = 0.0; $gapAll = 0.0; $applyMax = 0.0; $applyAvg = 0.0; $ageAvg = 0.0
    $jumps = 0; $driftOn = 0; $driftOff = 0; $backend = ""
    if ($stat -match "Recv=(\d+)") { $recv = [int]$Matches[1] }
    if ($stat -match "Rate=([0-9.]+)/s") { $rate = [double]$Matches[1] }
    if ($stat -match "MaxGap=([0-9.]+)ms") { $gap = [double]$Matches[1] }
    if ($stat -match "MaxGapAll=([0-9.]+)ms") { $gapAll = [double]$Matches[1] }
    if ($stat -match "ApplyAvg=([0-9.]+)ms") { $applyAvg = [double]$Matches[1] }
    if ($stat -match "ApplyMax=([0-9.]+)ms") { $applyMax = [double]$Matches[1] }
    if ($stat -match "AgeAvg=([0-9.]+)ms") { $ageAvg = [double]$Matches[1] }
    if ($stat -match "Jumps=(\d+)") { $jumps = [int]$Matches[1] }
    if ($stat -match "DriftOn=(\d+)") { $driftOn = [int]$Matches[1] }
    if ($stat -match "DriftOff=(\d+)") { $driftOff = [int]$Matches[1] }
    if ($stat -match "Backend=(\w+)") { $backend = $Matches[1] }
    if ($recv -ge 120) { Write-Host "OK: Host hat $recv Client-Eingaben empfangen." }
    else { Write-Host "FAIL: Host empfing nur $recv Client-Eingaben."; $ok = $false }
    if ($rate -ge 55 -and $rate -le 65) { Write-Host "OK: Host empfaengt Client-Eingaben mit $rate /s (60 Hz)." }
    else { Write-Host "FAIL: Host-Empfangsrate $rate /s ausserhalb 55..65."; $ok = $false }
    if ($gap -le 50) { Write-Host "OK: Groesster Empfangsabstand im laufenden Spiel $gap ms <= 50 ms (inkl. Start/Uebergang: $gapAll ms)." }
    else { Write-Host "FAIL: Empfangsabstand im laufenden Spiel $gap ms > 50 ms."; $ok = $false }
    if ($applyMax -le 25) { Write-Host "OK: Eingabe wirkt spaetestens nach $applyMax ms im Host-Sim-Schritt (Mittel $applyAvg ms)." }
    else { Write-Host "FAIL: Anwendungsverzoegerung $applyMax ms > 25 ms."; $ok = $false }
    if ($ageAvg -le 25) { Write-Host "OK: Mittleres Alter der angewandten Eingabe $ageAvg ms <= 25 ms." }
    else { Write-Host "FAIL: Mittleres Eingabealter $ageAvg ms > 25 ms."; $ok = $false }
    if ($jumps -ge 4) { Write-Host "OK: Host sah $jumps kurze Jump-Pulse (80 ms) ueber den Netzpfad." }
    else { Write-Host "FAIL: Host sah nur $jumps Jump-Pulse (erwartet >= 4)."; $ok = $false }
    if ($driftOn -ge 4 -and $driftOff -ge 3) { Write-Host "OK: Host sah Powerslide-Halten ($driftOn mal an, $driftOff mal aus)." }
    else { Write-Host "FAIL: Powerslide-Flanken unvollstaendig (an=$driftOn aus=$driftOff)."; $ok = $false }
    if ($backend -eq "rocketsim") { Write-Host "OK: Host-Backend=rocketsim (wie Client Rocketsim=1)." }
    else { Write-Host "FAIL: Host-Backend='$backend' (erwartet rocketsim)."; $ok = $false }
} else {
    Write-Host "FAIL: Host-Log enthaelt keine NetInputStats-Zeile (Log: $nmHostLog)."; $ok = $false
}

# --- Phase 4 (P7a-4): Host mit -physics=rocketsim, Client sieht repliziertes bUseRocketSim ---
Stop-Tree $hostProc
$rsHostLog = Join-Path $OutDir "host-robotsim.log"
$rsClientLog = Join-Path $OutDir "client-rocketsim.log"
Remove-Item $rsHostLog, $rsClientLog -ErrorAction SilentlyContinue
$rsHostProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autohost", "-netmatch", "-AutoHostPort=$Port", "-physics=rocketsim",
    "-nullrhi", "-nosound",
    "-abslog=`"$rsHostLog`"", "-unattended", "-nopause"
)
$rsReady = $false
for ($i = 0; $i -lt 90; $i++) {
    Start-Sleep -Seconds 2
    if ($rsHostProc.HasExited) { break }
    if (Test-PortOpen $Port $rsHostProc.Id) { $rsReady = $true; break }
}
if (-not $rsReady) { Write-Host "NETTEST FAIL: RocketSim-Host hat Port $Port nicht geoeffnet."; Stop-Tree $rsHostProc; exit 1 }
$rsClientProc = Start-Process -PassThru -NoNewWindow -FilePath $Editor -ArgumentList @(
    "`"$Proj`"", "-game", "-autojoin", "-netmatch", "-AutoJoinAddress=127.0.0.1", "-AutoJoinPort=$Port",
    "-nullrhi", "-nosound",
    "-abslog=`"$rsClientLog`"", "-unattended", "-nopause"
)
$rsExited = $rsClientProc.WaitForExit(300000)
if (-not $rsExited) { Stop-Tree $rsClientProc; Write-Host "NETTEST FAIL: RocketSim-Client liess sich nicht beenden (Timeout)."; Stop-Tree $rsHostProc; exit 1 }
$rsClientTxt = if (Test-Path $rsClientLog) { Get-Content $rsClientLog -Raw } else { "" }
if ($rsClientTxt -match "NetMatch Ende:.*Rocketsim=1") { Write-Host "OK: Client sieht repliziertes Rocketsim=1." }
else { Write-Host "FAIL: Client meldet kein Rocketsim=1 (Log: $rsClientLog)."; $ok = $false }
if ($rsClientTxt -match "SimRotChanged=1") { Write-Host "OK: RocketSim-Client sieht geaenderte SimRot." }
else { Write-Host "FAIL: RocketSim-Client meldet keine SimRot-Aenderung."; $ok = $false }
if ($rsClientTxt -match "FwdZ3D=1") { Write-Host "OK: RocketSim-Client-SimRot neigt sich in 3D (|Fwd.Z| > 0,2)." }
else { Write-Host "FAIL: RocketSim-Client meldet keinen 3D-Nachweis (Log: $rsClientLog)."; $ok = $false }
Stop-Tree $rsHostProc

# --- Auswertung ---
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
