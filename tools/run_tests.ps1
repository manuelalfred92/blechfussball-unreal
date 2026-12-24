param(
    [string]$Godot = $env:GODOT_BIN
)

# Führt alle automatisierten Tests von Blechfussball aus.
# Beispiel: .\tools\run_tests.ps1 -Godot "C:\Pfad\zu\Godot_v4.8-stable_win64_console.exe"

$ErrorActionPreference = "Continue"
if ([string]::IsNullOrWhiteSpace($Godot)) {
    $cmd = Get-Command godot, godot4 -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -eq $cmd) { throw "Godot nicht gefunden. Bitte -Godot <Pfad zur Godot-Konsole> angeben." }
    $Godot = $cmd.Source
}
$project = Split-Path -Parent $PSScriptRoot
$failed = 0

function Invoke-Godot {
    param([string[]]$GodotArgs)
    $lines = & $Godot @GodotArgs 2>&1 | ForEach-Object { $_.ToString() }
    $code = $LASTEXITCODE
    $lines | ForEach-Object { Write-Host $_ }
    return $code
}

Write-Host "== 1) Logik-Tests (Headless) =="
$code1 = Invoke-Godot @("--headless", "--path", $project, "--script", "res://tests/run_tests.gd")
if ($code1 -ne 0) { $failed++ }

Write-Host "== 2) Smoke-Test Welt/HUD/Lobby =="
$code2 = Invoke-Godot @("--headless", "--path", $project, "res://tests/smoke_ui_world.tscn")
if ($code2 -ne 0) { $failed++ }

$tmp = Join-Path ([System.IO.Path]::GetTempPath()) "blechfussball_tests"
New-Item -ItemType Directory -Force -Path $tmp | Out-Null

Write-Host "== 3) Netzwerk-Harness (Host + Client, ENet) =="
$hostLog = Join-Path $tmp "net_host.log"
Remove-Item $hostLog -ErrorAction SilentlyContinue
$hostProc = Start-Process -FilePath $Godot -ArgumentList @("--headless", "--path", $project, "res://tests/net_harness.tscn", "--", "host", "17777", "4") -RedirectStandardOutput $hostLog -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 1500
$code3 = Invoke-Godot @("--headless", "--path", $project, "res://tests/net_harness.tscn", "--", "client", "17777", "4")
$hostProc.WaitForExit(30000) | Out-Null
$hostText = Get-Content $hostLog -ErrorAction SilentlyContinue | Out-String
Write-Host $hostText
if ($code3 -ne 0 -or $hostText -notmatch "HARNESS_OK") { $failed++ }

Write-Host "== 4) End-to-End Main-Flow (Host + Client, ENet) =="
$flowLog = Join-Path $tmp "flow_host.log"
Remove-Item $flowLog -ErrorAction SilentlyContinue
$flowProc = Start-Process -FilePath $Godot -ArgumentList @("--headless", "--path", $project, "res://tests/main_flow.tscn", "--", "host", "17788") -RedirectStandardOutput $flowLog -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 1500
$code4 = Invoke-Godot @("--headless", "--path", $project, "res://tests/main_flow.tscn", "--", "client", "17788")
$flowProc.WaitForExit(60000) | Out-Null
$flowText = Get-Content $flowLog -ErrorAction SilentlyContinue | Out-String
Write-Host $flowText
if ($code4 -ne 0 -or $flowText -notmatch "FLOW_OK") { $failed++ }

Write-Host "== 5) Lokale Offline-Modi (Training, Bots) =="
$code5 = Invoke-Godot @("--headless", "--path", $project, "res://tests/local_modes.tscn")
if ($code5 -ne 0) { $failed++ }

Write-Host "== 6) Trainingsmodi (Physik: Schuss/Flanke) =="
$code6 = Invoke-Godot @("--headless", "--path", $project, "res://tests/training_modes.tscn")
if ($code6 -ne 0) { $failed++ }

if ($failed -gt 0) {
    Write-Host "ERGEBNIS: $failed Testgruppe(n) fehlgeschlagen."
    exit 1
}
Write-Host "ERGEBNIS: Alle Testgruppen bestanden."
exit 0
