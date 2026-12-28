# G4-Nachtrag 28.12.2026: Dev-Modus (D1) und Tag/Nacht-Arena (N1/N2)

## D1 Dev-Modus im Pausenmenü
- `BFDebug.h/.cpp`: `G_BFDevMode` (Start `false`, nicht gespeichert), `GetBFDevMode()`, `SetBFDevMode()`, `ToggleBFDevMode()`; `BFShowHitboxEnabled()` liefert jetzt `G_BFDevMode || CVar != 0`.
- `BFMenuWidget.h/.cpp`: Button „Dev-Modus: AUS/AN“ im Pause-Panel (nach „Weiter“); `MakeButton` um optionalen `UTextBlock** OutLabel` erweitert; `RefreshDevModeLabel()`; Refresh in `ShowPause`.
- Wirkung: bestehende Hitbox-Anzeige (`BFCarActor::UpdateCarDebug`: aktive Auto-Hitbox + 4 Räder; `BFBallActor::Tick`: Ballringe) unabhängig vom CVar `bf.ShowHitbox`. Kein CVar-Eingriff, keine Physik-/Netzänderung.

## N1/N2 Tag/Nacht
- `BFSettings.h/.cpp`: `bNightMode` (Datei `blechfussball_settings.txt`: `NightMode=0|1`, Standard 0); `-bf.Night=0|1` token-genau; Vorrang CLI-Token > Autoshot (ohne Token immer Tag) > gespeicherte Einstellung. Funktionen: `BFParseNightModeFromCommandLine`, `BFResolveNightModeValue`, `BFResolveNightMode`.
- `BFArena.h/.cpp`: `FBFLightPreset`, `BFArena::GetLightPreset(bool)`, `BFArena::ApplyLighting(UWorld*, bool)`; Actor-Tags `BFNightSky/Sun/Bounce/Fill/SkyLight/Flood/Fog`; Aufruf am Ende von `Build()` und in `ABFPlayerController::BeginPlay()` (nach `G_BFSettings.Load()`) sowie beim Umschalten (`ApplyArenaLighting()`). Keine statischen Actor-Zeiger (GC-sicher wie G1).
- `tools/ue/import_g2_sky.py`: `M_BFSky` um Vector-Parameter `Tint` erweitert (RGB-Maske, multipliziert mit `Intensity * Cube`); Import Exit 0 (T_SkyHDRI + M_BFSky neu).
- Schalter „Arena: TAG/NACHT“ in Pause und Einstellungen (`BFMenuWidget`), speichert `bNightMode` und ruft `ApplyArenaLighting()`; Labels werden beim Öffnen aktualisiert.
- **Tag = G2-Werte unverändert** (Sonne 3,2; Bounce 1,5; Fill 0,95; SkyLight 1,25; Himmel 1,12 Tint 1; Flutlicht 10.000/6.500; Nebel 0,0025).
- **Nacht (am Autoshot abgestimmt v3):** Sonne 0,45 (0,55/0,68/1,0); Bounce 0,30; Fill 0,45; SkyLight 0,65 (LowerHem 0,04/0,05/0,08); Himmel Intensität 0,14, Tint (0,16/0,25/0,52); Flutlicht 240.000 / Radius 16.000 (1,0/0,98/0,94); Nebel Dichte 0,0025, Inscatter (0,02/0,035/0,07), Directional (0,10/0,14/0,28). (v1: zu dunkel; v2: Flutlicht 180.000/SkyLight 0,45 sichtbar; v3: Feld/Linien klarer, FPS 139,96.)
- Test `Blechfussball.Settings.NightMode` (`Tests\BFSettingsTests.cpp`): Parser (Token/Präfix/Zahl), Vorrang, Tag-Preset = G2, Nacht weicht ab; schreibt nicht in die Einstellungsdatei. `tools\physiktest.ps1`: 79 Tests erwartet.

## Prüfung
- Build Succeeded (Editor).
- Autoshot Tag: Exit 0, `G4_day_kickoff.png` (erster Lauf mit „Preparing Shaders“ wegen Material-Neukompilierung), `G4_day_drive.png` normal (Tag-Look unverändert).
- Autoshot Nacht (`-bf.Night=1 -autoshot`): Exit 0, FPS 139,96; `G4_night_kickoff.png`, `G4_night_drive.png` (Feld grün lesbar, Ball/Linien/Tribünen sichtbar, dunkelblauer Himmel, Pads + LED-Rahmen leuchten); Log `G4-nacht: Lichtpreset NACHT (11 Actors)`.
- `physiktest.ps1`: **79/79** Tests, 31 Messwerte unverändert.
- `assetgate.ps1`: ASSETGATE OK.
- `nettest.ps1`: NETTEST PASS.
- Headless-Smoke (`-autotrain`): Exit 0, Log `Lichtpreset TAG (11 Actors)`.

## N3 Client-Arena (28.12.2026 umgesetzt)
- **Befund vorher:** Lokaler Host (Listener) + beigetretener Client (`-autojoin -netmatch --screenshot ... -bf.MaxFPS=15`): Client-Log nach dem Travel `G4-Nacht: Lichtpreset TAG (0 Actors)`; Screenshot `G4_client_n3.png` = Hauptmenü auf schwarzem Hintergrund. Ursache: `BFArena::Build` lief nur in `ABFGameMode::BuildArenaOnce`, den es auf `NM_Client` nicht gibt.
- **Fix:** `BFPlayerController::EnsureClientArena()` (nur `NM_Client` + lokaler Controller, einmal pro Welt): `BFArena::Build(GetWorld(), ClientPadVisuals)` und danach `ApplyArenaLighting()`. `ABFPlayerController::Tick` auf Clients: `BFArena::PulsePads` lokal + `BFArena::SetPadVisible` aus dem replizierten `ABFGameState::PadActive` (Index-Schranke min beider Arrays). Host/ListenServer/Standalone unverändert (`EnsureClientArena` bricht dort ab).
- **Prüfung:** Build Succeeded. Host (Port 7790) + Client (`-autojoin -netmatch -bf.Night=1 --screenshot ... -bf.MaxFPS=15`): Client-Log `N3: Arena lokal auf Client aufgebaut (34 PadVisuals)`, `G4-Nacht: Lichtpreset NACHT (11 Actors)`; Screenshot `G4_client_n3_night.png` zeigt die Arena in Nacht hinter dem Hauptmenü. Danach `physiktest.ps1` 79/79, `nettest.ps1` NETTEST PASS, `assetgate.ps1` OK, Smoke Exit 0.
