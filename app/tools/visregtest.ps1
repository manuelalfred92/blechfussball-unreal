# G6 - Visuelle Regression (.ai\plan\GRAFIK.md): feste Szenen aufnehmen und mit
# der abgenommenen Baseline vergleichen (tools\art\compare_png.js: hoechstens
# 1 % der Pixel mit Kanaldifferenz > 8/255).
#
#   visregtest.ps1                      Aufnehmen und vergleichen
#   visregtest.ps1 -UpdateBaseline      Baseline neu aufnehmen (nur nach Sichtabnahme)
#   visregtest.ps1 -CandidateDir <dir>  nur vorhandene Bilder vergleichen
#
# Exit: 0 = PASS, 1 = Abweichung, 2 = Lauf-/Aufruffehler.
param(
    [switch]$UpdateBaseline,
    [switch]$SkipBuild,
    [string[]]$Scenes = @("day", "night", "wall", "corner", "post", "garage"),
    [string]$BaselineDir = "",
    [string]$CandidateDir = "",
    [string]$OutDir = "",
    [string]$UE = "C:\Users\manue\Epic Games\UE_5.9"
)

$ErrorActionPreference = "Stop"
$App    = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Proj   = Join-Path $App "Blechfussball.uproject"
$Build  = Join-Path $UE "Engine\Build\BatchFiles\Build.bat"
$Editor = Join-Path $UE "Engine\Binaries\Win64\UnrealEditor.exe"
$Cmp    = Join-Path $PSScriptRoot "art\compare_png.js"
$Shots  = Join-Path $App "Saved\Screenshots"
$Settings = Join-Path $App "Saved\blechfussball_settings.txt"
if (-not $BaselineDir) { $BaselineDir = Join-Path $App ".ai\grafik\baseline" }
if (-not $OutDir)      { $OutDir = Join-Path $App "Saved\VisReg" }

function Stop-Run([string]$Msg) { Write-Host "VISREG ERROR: $Msg"; exit 2 }

# Szene -> zusaetzliche Schalter. "garage" liefert viele Bilder, alle anderen
# das Kickoff-Bild der -autoshot-Sonde (das Fahrbild haengt an der Framerate
# und ist fuer einen Pixelvergleich ungeeignet).
$SceneArgs = @{
    day    = "-bf.Night=0"
    night  = "-bf.Night=1"
    wall   = "-bf.Night=0 -bf.ShotWall=2"
    corner = "-bf.Night=0 -bf.ShotWall=3"
    post   = "-bf.Night=0 -bf.ShotWall=7 -bf.ShotCarCam"
    garage = "-bf.ShotGarage"
}
# powershell -File uebergibt "a,b" als eine Zeichenkette.
$Scenes = @($Scenes | ForEach-Object { $_ -split "," } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $Scenes) {
    if (-not $SceneArgs.ContainsKey($s)) { Stop-Run "unbekannte Szene '$s' (moeglich: $($SceneArgs.Keys -join ', '))" }
}
if (-not (Get-Command node -ErrorAction SilentlyContinue)) { Stop-Run "node nicht gefunden" }
if ($UpdateBaseline -and $CandidateDir) { Stop-Run "-UpdateBaseline und -CandidateDir schliessen sich aus" }

function Get-SettingsText {
    if (-not (Test-Path $Settings)) { return "" }
    # Nur darstellungsrelevante Zeilen (Kamera, Auto, Nacht), ohne Spielername.
    (Get-Content $Settings | Where-Object { $_ -match "^(Camera|CarModel|NightMode)" } | Sort-Object) -join "; "
}

function Invoke-Scene([string]$Scene, [string]$Target) {
    $log = Join-Path $OutDir "$Scene.log"
    Remove-Item $log -ErrorAction SilentlyContinue
    $start = Get-Date
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Editor
    $psi.Arguments = "`"$Proj`" -game -autoshot -physics=rocketsim -windowed -ResX=1280 -ResY=720 -nosound -unattended -nopause -UseFixedTimeStep -FPS=60 -bf.Ball=0 $($SceneArgs[$Scene]) `"-abslog=$log`""
    $psi.UseShellExecute = $false
    $p = [System.Diagnostics.Process]::Start($psi)
    if (-not $p.WaitForExit(300000)) {
        & taskkill /T /F /PID $p.Id | Out-Null
        Stop-Run "Szene '$Scene': Zeitueberschreitung (Log: $log)"
    }
    if ($p.ExitCode -ne 0) { Stop-Run "Szene '$Scene': Editor-ExitCode $($p.ExitCode) (Log: $log)" }
    # Nur Bilder aus diesem Lauf zaehlen.
    if ($Scene -eq "garage") {
        $files = @(Get-ChildItem (Join-Path $Shots "Garage") -Filter *.png -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $start })
        if ($files.Count -eq 0) { Stop-Run "Szene 'garage': keine neuen Bilder (Log: $log)" }
        foreach ($f in $files) { Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $Target "garage_$($f.Name)") -Force }
        Write-Host "Szene garage: $($files.Count) Bilder"
    } else {
        $f = Get-Item (Join-Path $Shots "BF_autoshot_kickoff.png") -ErrorAction SilentlyContinue
        if (-not $f -or $f.LastWriteTime -lt $start -or $f.Length -eq 0) { Stop-Run "Szene '$Scene': kein neues Bild (Log: $log)" }
        Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $Target "$Scene.png") -Force
        Write-Host "Szene ${Scene}: 1 Bild"
    }
}

New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

if (-not $UpdateBaseline -and -not (Test-Path (Join-Path $BaselineDir "manifest.json"))) {
    Stop-Run "keine Baseline in $BaselineDir (zuerst -UpdateBaseline nach der Sichtabnahme)"
}

if (-not $CandidateDir) {
    if (Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
        Stop-Run "ein Unreal-Editor laeuft bereits; er wuerde die Aufnahmen stoeren"
    }
    if (-not $SkipBuild) {
        & $Build BlechfussballEditor Win64 Development "-Project=$Proj" -WaitMutex
        if ($LASTEXITCODE -ne 0) { Stop-Run "Build mit ExitCode $LASTEXITCODE" }
    }
    $CandidateDir = Join-Path $OutDir "candidate"
    if (Test-Path $CandidateDir) { Remove-Item (Join-Path $CandidateDir "*.png") -Force }
    New-Item -ItemType Directory -Path $CandidateDir -Force | Out-Null
    foreach ($s in $Scenes) { Invoke-Scene $s $CandidateDir }
}

if ($UpdateBaseline) {
    New-Item -ItemType Directory -Path $BaselineDir -Force | Out-Null
    # Nur die neu aufgenommenen Szenen ersetzen, andere bleiben erhalten.
    foreach ($s in $Scenes) {
        $pattern = if ($s -eq "garage") { "garage_*.png" } else { "$s.png" }
        Remove-Item (Join-Path $BaselineDir $pattern) -Force -ErrorAction SilentlyContinue
        Copy-Item (Join-Path $CandidateDir $pattern) -Destination $BaselineDir -Force
    }
    $commit = (& git -C $App rev-parse --short HEAD)
    $dirty = @(& git -C $App status --porcelain -- Source Content).Count
    [ordered]@{
        date = (Get-Date -Format "yyyy-MM-dd HH:mm")
        commit = "$commit"
        uncommittedSourceContent = $dirty
        settings = "$(Get-SettingsText)"
    } | ConvertTo-Json | Set-Content (Join-Path $BaselineDir "manifest.json") -Encoding UTF8
    $n = @(Get-ChildItem $BaselineDir -Filter *.png).Count
    Write-Host "VISREG BASELINE: $n Bilder in $BaselineDir (Commit $commit, $dirty uncommittete Dateien)"
    exit 0
}

$manifest = Get-Content (Join-Path $BaselineDir "manifest.json") -Raw | ConvertFrom-Json
$now = "$(Get-SettingsText)"
if ($manifest.settings -ne $now) {
    Write-Host "VISREG WARNUNG: Spieleinstellungen weichen von der Baseline ab."
    Write-Host "  Baseline: $($manifest.settings)"
    Write-Host "  Jetzt:    $now"
}

$wanted = foreach ($s in $Scenes) {
    if ($s -eq "garage") { "garage_*.png" } else { "$s.png" }
}
$names = @(
    foreach ($w in $wanted) {
        Get-ChildItem (Join-Path $BaselineDir $w) -ErrorAction SilentlyContinue | ForEach-Object Name
        Get-ChildItem (Join-Path $CandidateDir $w) -ErrorAction SilentlyContinue | ForEach-Object Name
    }
) | Sort-Object -Unique
if ($names.Count -eq 0) { Stop-Run "keine Bilder zu vergleichen" }

$rows = @()
$fail = 0
foreach ($w in $wanted) {
    if (-not (Test-Path (Join-Path $BaselineDir $w))) { $rows += "FAIL $w : keine Baseline"; $fail++ }
}
foreach ($n in $names) {
    $b = Join-Path $BaselineDir $n
    $c = Join-Path $CandidateDir $n
    if (-not (Test-Path $b)) { $rows += "FAIL $n : nicht in der Baseline"; $fail++; continue }
    if (-not (Test-Path $c)) { $rows += "FAIL $n : nicht aufgenommen"; $fail++; continue }
    $out = & node $Cmp $b $c
    $code = $LASTEXITCODE
    if ($code -ge 2) { Stop-Run "Vergleich von $n fehlgeschlagen" }
    if ($code -ne 0) { $fail++ }
    $rows += "$(if ($code -eq 0) { 'OK  ' } else { 'FAIL' }) $n : $out"
}

$rows | ForEach-Object { Write-Host $_ }
$verdict = if ($fail -eq 0) { "PASS" } else { "FAIL" }
$summary = "VISREG $verdict ($($names.Count) Bilder, $fail Abweichungen; Baseline $($manifest.commit) vom $($manifest.date))"
@($summary) + $rows | Set-Content (Join-Path $OutDir "report.txt") -Encoding UTF8
Write-Host $summary
if ($fail -eq 0) { exit 0 }
exit 1
