# P1/P3 - Messstand: Editor bauen und Blechfussball.* headless ausfuehren
# (Physics.* misst FBFSim, Arena.* prueft BFArenaGeometry). Die Physik-Tests
# messen FBFSim direkt (ohne Welt); die Arena-Tests sind reine Geometrie.
# Die Tests messen FBFSim direkt (ohne Welt) und schreiben MESSWERT-Zeilen nach
# Saved\PhysicsTests\messwerte.txt sowie ins Automation-Log. Abweichungen vom
# Sollwert lassen die Tests NICHT fehlschlagen - nur Abstuerze / nicht
# ausgefuehrte Tests sind Fehler. Ergebnis-Auswertung hier: Build + Editor-Exit
# + Vorhandensein der erwarteten Messwerte.
param(
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"
$App    = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Proj   = Join-Path $App "Blechfussball.uproject"
$UE     = "C:\Users\manue\Epic Games\UE_5.9"
$Build  = Join-Path $UE "Engine\Build\BatchFiles\Build.bat"
$Editor = Join-Path $UE "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$OutDir = Join-Path $App "Saved\PhysicsTests"
$Mess   = Join-Path $OutDir "messwerte.txt"
$Log    = Join-Path $OutDir "automation.log"

if (-not (Test-Path $Build))  { Write-Host "PHYSIKTEST FAIL: Build.bat fehlt: $Build"; exit 1 }
if (-not (Test-Path $Editor)) { Write-Host "PHYSIKTEST FAIL: UnrealEditor-Cmd.exe fehlt: $Editor"; exit 1 }
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }

if (-not $SkipBuild) {
    Write-Host "== Build BlechfussballEditor =="
    & $Build BlechfussballEditor Win64 Development "-Project=$Proj" -WaitMutex
    if ($LASTEXITCODE -ne 0) { Write-Host "PHYSIKTEST FAIL: Build mit ExitCode $LASTEXITCODE."; exit 1 }
} else {
    Write-Host "== Build uebersprungen (-SkipBuild) =="
}

# Messwerte werden angehaengt - vorher leeren, damit der Lauf eindeutig ist.
Remove-Item $Mess, $Log -ErrorAction SilentlyContinue

Write-Host "== Automation: Blechfussball. (Physics + Arena, explizit -physics=legacy) =="
# P10a: Legacy-Gruppe explizit mit -physics=legacy starten, damit die
# 31 Legacy-Messwerte wertgleich bleiben (die Physik-Tests messen FBFSim
# direkt, RocketSim-Tests erzeugen eigene Arenen).
& $Editor "$Proj" -physics=legacy -ExecCmds="Automation RunTests Blechfussball." `
    -TestExit="Automation Test Queue Empty" `
    -ReportExportPath="$OutDir" -unattended -nullrhi -nosound "-abslog=$Log"
$EditorExit = $LASTEXITCODE
if ($EditorExit -ne 0) {
    Write-Host "PHYSIKTEST FAIL: Editor-ExitCode $EditorExit (Log: $Log)."
    exit 1
}
if (-not (Test-Path $Mess)) { Write-Host "PHYSIKTEST FAIL: Keine $Mess erzeugt (Log: $Log)."; exit 1 }

# Automation-Ergebnisse aus dem Log: Jeder ausgefuehrte Test muss Success
# sein (frueher wurde nur ueber Messwerte geprueft - ein Fail war unsichtbar).
$LogTxt = Get-Content $Log -Raw -ErrorAction SilentlyContinue
if ($LogTxt -match "Test Completed\. Result=\{Fail\}") {
    $Failed = @([regex]::Matches($LogTxt, "Test Completed\. Result=\{Fail\} Name=\{(\w+)\} Path=\{([^}]+)\}") | ForEach-Object { $_.Groups[2].Value }) -join ", "
    Write-Host "PHYSIKTEST FAIL: Fehlgeschlagene Tests: $Failed (Log: $Log)."
    exit 1
}
$Completed = @([regex]::Matches($LogTxt, "Test Completed\. Result=\{Success\} Name=\{[^}]+\} Path=\{(Blechfussball\.[^}]+)\}"))
# Vollstaendige erwartete Liste (92 Tests, zuletzt + Adapter.CarHitboxes (Hitbox-Klassen); davor + Settings.Graphics (L2 Grafikmenue); davor + Ball.Mesh, RocketSim.StepRateReference, RocketSim.SpinReference, Adapter.PowerslideReference, Adapter.ControlSemantics (P10-Rest); davor RocketSim.ArenaContacts (P10i), Camera.CarCameraMotion, Match.DemolitionToggle, Settings.NameTagSize, Input.KeyBindings Mausbelegung) - abgeleitet aus den
# IMPLEMENT_SIMPLE_AUTOMATION_TEST-Eintraegen in Source\Blechfussball\Tests.
# Bei neuen Tests hier ergaenzen; ein fehlender Eintrag muss den Lauf fehlschlagen lassen.
$Expected = @(
    "Blechfussball.Ball.Mesh",
    "Blechfussball.Arena.Determinism", "Blechfussball.Arena.Dimensions",
    "Blechfussball.Arena.Normals", "Blechfussball.Arena.Seams", "Blechfussball.Arena.VisualRampClearance",
    "Blechfussball.Match.BallHitEvent", "Blechfussball.Match.BallHitNoContactNoHit",
    "Blechfussball.Match.BallHitOnlyTouchingCar", "Blechfussball.Match.DemolitionDuringGoalPause", "Blechfussball.Match.DemolitionToggle",
    "Blechfussball.Match.FormatChangeCarCount", "Blechfussball.Match.GoalOnce",
    "Blechfussball.Match.HitVolumeThreshold", "Blechfussball.Match.KickoffAndDrive",
    "Blechfussball.Match.MeasurementRocketSim", "Blechfussball.Match.OvertimeOnTie",
    "Blechfussball.Match.PadPickup", "Blechfussball.Match.PadsAssignment",
    "Blechfussball.Match.BallRotationIntegration", "Blechfussball.Match.CameraYawFromQuat",
    "Blechfussball.Match.OrientationAdapterDeliversQuat", "Blechfussball.Match.OrientationLegacyAndRocketSim",
    "Blechfussball.Match.OrientationRoundtrip", "Blechfussball.Match.PitchRollSigns", "Blechfussball.Match.RespawnAfterDemolition",
    "Blechfussball.Match.Step60Hz", "Blechfussball.Match.TeamSizes",
    "Blechfussball.Match.TrainingModes", "Blechfussball.Match.TrainingResetSurvivesStep",
    "Blechfussball.Match.TwoShotsCounted",
    "Blechfussball.Adapter.AirControls", "Blechfussball.Adapter.AirControlsRotated",
    "Blechfussball.Adapter.BallHitScale", "Blechfussball.Adapter.BallMassOverride", "Blechfussball.Adapter.BackendSwitch",
    "Blechfussball.Adapter.CoordinateRoundtrip", "Blechfussball.Adapter.ControlSemantics", "Blechfussball.Adapter.EffectiveRocketSimConfig",
    "Blechfussball.Adapter.FullThrottle", "Blechfussball.Adapter.GravityScale",
    "Blechfussball.Adapter.CarHitboxes",
    "Blechfussball.Adapter.GoalEvent", "Blechfussball.Adapter.HitboxMode",
    "Blechfussball.Adapter.Jump", "Blechfussball.Adapter.PowerslideReference", "Blechfussball.Adapter.RemoveCarMiddle",
    "Blechfussball.Adapter.StateRoundtrip", "Blechfussball.Adapter.StateSanitize",
    "Blechfussball.Adapter.SteerRight", "Blechfussball.Adapter.SteerScale",
    "Blechfussball.Physics.Acceleration", "Blechfussball.Physics.AirSteering",
    "Blechfussball.Physics.BallBounce", "Blechfussball.Physics.BallContactHeight",
    "Blechfussball.Physics.BallFall", "Blechfussball.Physics.BoostGround",
    "Blechfussball.Physics.Flight", "Blechfussball.Physics.InputClamp",
    "Blechfussball.Physics.InputConstructors", "Blechfussball.Physics.Jump",
    "Blechfussball.Physics.WallJump",
    "Blechfussball.Camera.AngleSetting", "Blechfussball.Camera.BallCamFraming", "Blechfussball.Camera.CarCameraMotion", "Blechfussball.Camera.GoalCamera", "Blechfussball.Camera.OrbitCenter", "Blechfussball.Camera.RLCameraFraming", "Blechfussball.Camera.RenderInterp", "Blechfussball.Camera.WallCamera",
    "Blechfussball.Profile.Contact", "Blechfussball.Profile.RLNah",
    "Blechfussball.Settings.Graphics", "Blechfussball.Settings.NameTagSize", "Blechfussball.Settings.NightMode",
    "Blechfussball.Input.Cadence60", "Blechfussball.Input.GamepadMapping",
    "Blechfussball.Input.JumpEdgeAndHold", "Blechfussball.Input.KeyBindings",
    "Blechfussball.RocketSim.AirRoll", "Blechfussball.RocketSim.ArenaContacts", "Blechfussball.RocketSim.CarBallReference",
    "Blechfussball.RocketSim.FlightReference", "Blechfussball.RocketSim.InitAndRest",
    "Blechfussball.RocketSim.Jump", "Blechfussball.RocketSim.MeshCollision",
    "Blechfussball.RocketSim.MeshExport", "Blechfussball.RocketSim.MissingMesh",
    "Blechfussball.RocketSim.RawPitchSign", "Blechfussball.RocketSim.SideWallExtent",
    "Blechfussball.RocketSim.SpinReference", "Blechfussball.RocketSim.StepRateReference"
)
$Present = @($Completed | ForEach-Object { $_.Groups[1].Value })
$MissingTests = @($Expected | Where-Object { $_ -notin $Present })
if ($MissingTests.Count -gt 0) {
    Write-Host "PHYSIKTEST FAIL: Tests nicht erfolgreich: $($MissingTests -join ', ') (Log: $Log)."
    exit 1
}
# Bidirektional (P7a-5): auch Tests im Log, die nicht in $Expected stehen, melden.
$UnexpectedTests = @($Present | Where-Object { $_ -notin $Expected })
if ($UnexpectedTests.Count -gt 0) {
    Write-Host "PHYSIKTEST FAIL: Tests im Log, aber nicht in `$Expected: $($UnexpectedTests -join ', ') (Log: $Log)."
    exit 1
}
Write-Host "Automation: $($Completed.Count) Tests erfolgreich (erwartet: $($Expected.Count))."

$Required = @(
    "Beschleunigung_Tempo_nach_5s", "Boost_Hoechsttempo_Peak",
    "Sprung_kurz_Maxhoehe", "Sprung_gehalten_Maxhoehe", "Doppelsprung_Gesamt_Maxhoehe",
    "Ballfall_EffBeschleunigung", "Ball_Rueckprall_Maxhoehe",
    "Flug_Maxhoehe_mit_Boost", "WandSprung_Maxhoehe",
    "Ballkontakt_MinPosZ", "Luftsteuerung_DeltaYaw_nach_0.5s"
)
$Txt = Get-Content $Mess -Raw
$Missing = @($Required | Where-Object { $Txt -notmatch [regex]::Escape($_) })
if ($Missing.Count -gt 0) {
    Write-Host "PHYSIKTEST FAIL: Fehlende Messwerte: $($Missing -join ', ') (Log: $Log)."
    exit 1
}
if ($Txt -notmatch "MESSWERT ") { Write-Host "PHYSIKTEST FAIL: Keine MESSWERT-Zeilen in $Mess."; exit 1 }

Write-Host "PHYSIKTEST PASS ($((Get-Content $Mess).Count) Messwerte, Log: $Log)"
Get-Content $Mess
exit 0
