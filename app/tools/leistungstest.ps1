# L1 (.ai\PLAN.md): Leistungsmessung ohne FPS-Limit und VSync.
# Startet je Konfiguration ein 4v4-Bot-Match (-autobot, ca. 25 s), zeichnet mit
# dem CSV-Profiler auf und wertet die letzten Sekunden vor dem Ende aus.
#
#   leistungstest.ps1                       Editor-Lauf (-game)
#   leistungstest.ps1 -Exe <Blechfussball.exe> -Label paket   gepacktes Spiel (Development/Test)
#
# Vorher Unsloth/STRATA beenden: sonst bricht das Skript ab (-TrotzModellserver
# nur zum Ausprobieren des Skripts, die Zahlen sind dann ungueltig).
param(
    [string]$Exe = "",
    [string]$Label = "editor",
    [string[]]$Nur = @(),
    [double]$Sekunden = 15,
    [string]$ExtraArgs = "",   # z. B. "-bf.RT=0" (wird an die Kommandozeile gehaengt)
    [switch]$TrotzModellserver,
    [string]$UE = "C:\Users\manue\Epic Games\UE_5.9"
)
$ErrorActionPreference = "Stop"
$App = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Out = Join-Path $App "Saved\Leistung\$Label"
New-Item -ItemType Directory -Force $Out | Out-Null

$server = Get-Process llama-server, ollama, "LM Studio" -ErrorAction SilentlyContinue
if ($server -and -not $TrotzModellserver) {
    Write-Host "LEISTUNG ABBRUCH: Modellserver laeuft ($(($server.Name | Sort-Object -Unique) -join ', ')); er belegt die Grafikkarte."
    exit 2
}
if (Get-Process UnrealEditor, UnrealEditor-Cmd, Blechfussball -ErrorAction SilentlyContinue) {
    Write-Host "LEISTUNG ABBRUCH: ein Spiel oder Editor laeuft bereits."
    exit 2
}

if ($Exe) {
    $Exe = (Resolve-Path $Exe).Path
    $prefix = ""
    $csvDirs = @((Join-Path (Split-Path $Exe) "..\..\Saved\Profiling\CSV"), (Join-Path $env:LOCALAPPDATA "Blechfussball\Saved\Profiling\CSV"))
} else {
    $Exe = Join-Path $UE "Engine\Binaries\Win64\UnrealEditor.exe"
    $prefix = "`"$App\Blechfussball.uproject`" -game "
    $csvDirs = @((Join-Path $env:LOCALAPPDATA "UnrealEngine\5.9\Saved\Profiling\CSV"), (Join-Path $App "Saved\Profiling\CSV"))
}

# Name, Breite, Hoehe, r.ScreenPercentage, Nacht
$configs = @(
    @("1080p", 1920, 1080, 100, 0),
    @("1440p", 2560, 1440, 100, 0),
    @("4K-nativ", 3840, 2160, 100, 0),
    @("4K-TSR67", 3840, 2160, 67, 0),
    @("4K-TSR50", 3840, 2160, 50, 0),
    @("4K-nativ-Nacht", 3840, 2160, 100, 1)
)

function Get-Stat($values) {
    $s = @($values | Sort-Object)
    [pscustomobject]@{
        Mittel = ($s | Measure-Object -Average).Average
        P99    = $s[[Math]::Min($s.Count - 1, [int][Math]::Floor($s.Count * 0.99))]
    }
}

# powershell -File uebergibt "a,b" als eine Zeichenkette.
$Nur = @($Nur | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$results = @()
foreach ($c in $configs) {
    $name, $w, $h, $sp, $night = $c
    if ($Nur.Count -and $name -notin $Nur) { continue }
    $log = Join-Path $Out "$name.log"
    $start = Get-Date
    $arguments = $prefix + "-autobot -AutoBotFormat=4 -physics=rocketsim -windowed -ForceRes -ResX=$w -ResY=$h " +
        "-MaxFPS=0 -NoVSync -nosound -unattended -nopause -bf.Night=$night -bf.Ball=0 -csvCaptureFrames=1000000 " +
        "-ExecCmds=`"r.VSync 0,r.ScreenPercentage $sp`" $ExtraArgs `"-abslog=$log`""
    $p = Start-Process -FilePath $Exe -ArgumentList $arguments -PassThru
    if (-not $p.WaitForExit(300000)) {
        & taskkill /T /F /PID $p.Id | Out-Null
        Write-Host "${name}: Zeitueberschreitung (Log: $log)"; continue
    }
    $csv = $csvDirs | Where-Object { Test-Path $_ } | ForEach-Object { Get-ChildItem $_ -Filter *.csv } |
        Where-Object { $_.LastWriteTime -ge $start } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $csv) { Write-Host "${name}: keine CSV-Datei (Log: $log)"; continue }
    Copy-Item $csv.FullName (Join-Path $Out "$name.csv") -Force

    # Die vollstaendige Kopfzeile steht am Ende der Datei (vor den Metadaten).
    $lines = [IO.File]::ReadAllLines($csv.FullName)
    $header = $null
    for ($i = $lines.Count - 1; $i -ge 0; $i--) {
        if ($lines[$i].StartsWith("EVENTS,")) { $header = $lines[$i].Split(","); break }
    }
    $cols = "FrameTime", "GameThreadTime", "RenderThreadTime", "RHIThreadTime", "GPUTime"
    $idx = @{}
    foreach ($col in $cols) { $idx[$col] = [Array]::IndexOf($header, $col) }
    $rows = New-Object System.Collections.Generic.List[object]
    foreach ($line in $lines) {
        if ($line.StartsWith("EVENTS,") -or $line.StartsWith("[")) { continue }
        $f = $line.Split(",")
        $ft = 0.0
        if ($idx.FrameTime -lt $f.Count -and [double]::TryParse($f[$idx.FrameTime], [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$ft) -and $ft -gt 0) { $rows.Add($f) }
    }
    # Die letzten Bilder (Beenden) verwerfen, davor $Sekunden auswerten.
    $window = New-Object System.Collections.Generic.List[object]
    $sum = 0.0
    for ($i = $rows.Count - 6; $i -ge 0 -and $sum -lt $Sekunden * 1000; $i--) {
        $window.Add($rows[$i])
        $sum += [double]::Parse($rows[$i][$idx.FrameTime], [Globalization.CultureInfo]::InvariantCulture)
    }
    $stat = @{}
    foreach ($col in $cols) {
        if ($idx[$col] -lt 0) { continue }
        $stat[$col] = Get-Stat @($window | ForEach-Object { [double]::Parse($_[$idx[$col]], [Globalization.CultureInfo]::InvariantCulture) })
    }
    $res = [pscustomobject]@{
        Konfiguration = $name
        Bilder = $window.Count
        FPS = [Math]::Round(1000.0 / $stat.FrameTime.Mittel, 1)
        Frame_ms = [Math]::Round($stat.FrameTime.Mittel, 2)
        Frame_P99_ms = [Math]::Round($stat.FrameTime.P99, 2)
        Game_ms = [Math]::Round($stat.GameThreadTime.Mittel, 2)
        Draw_ms = [Math]::Round($stat.RenderThreadTime.Mittel, 2)
        RHIT_ms = [Math]::Round($stat.RHIThreadTime.Mittel, 2)
        GPU_ms = [Math]::Round($stat.GPUTime.Mittel, 2)
    }
    $results += $res
    Write-Host ("{0}: {1} FPS, Frame {2} ms, Game {3}, Draw {4}, RHIT {5}, GPU {6}" -f $name, $res.FPS, $res.Frame_ms, $res.Game_ms, $res.Draw_ms, $res.RHIT_ms, $res.GPU_ms)
}
$results | Export-Csv (Join-Path $Out "ergebnis.csv") -NoTypeInformation -Encoding UTF8
$results | Format-Table -AutoSize | Out-String -Width 200 | Write-Host
