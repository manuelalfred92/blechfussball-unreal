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

## Nachtrag 28.12.2026: Feldlinien als LED-Streifen + Nacht-Boost (Nutzerwunsch)
- **Wunsch:** „Im TAG und NACHT Modus die weißen Linien als integrierte LED-Streifen in den jeweiligen Farben blau und orange; im NACHT Modus alle farbigen Lichter deutlich heller.“
- **Textur (L1, `tools/art/gen_field_mask.ps1`):**
  - `T_FieldMask`: nur noch die Torraum-Füllungen (blau links, orange rechts); keine Linien/Mittelkreis mehr.
  - NEU `T_FieldLed.png` (4096x3311, RGBA sRGB, 3 uu/px, eigene erzeugte Textur): alle Feldlinien als LED-Maske (RGB = LED-Farbe, A = Maske) – linke Hälfte blau, rechte orange; Mittellinie in der Mitte geteilt, Mittelkreis-Ring und Mittelpunkt je links blau / rechts orange; Torraum-Linien, Torlinie, Rand-Stirnlinien und Team-Seitenlinien in Teamfarbe. LED-Farben sRGB: Blau (25,50,255), Orange (255,56,10) (zweimal vertieft, weil HDR-Emission sonst ausgewaschen/gelb wirkte). `T_FieldStripe` unverändert.
- **Material (`tools/ue/import_g3_field.py`, Import Exit 0):** `M_BFField` um `LedMask` (T_FieldLed) + `LedIntensity` (Default 3,0) erweitert; `BaseColor = lerp(lerp(Gras+Streifen, FieldMask, FieldMask.A), LedMask.RGB, LedMask.A)`, `Emissive = LedMask.RGB * LedMask.A * LedIntensity`. Import 3/3 Texturen.
- **C++ (L2, `BFArena.h/.cpp`, `BFSettingsTests.cpp`):**
  - `FBFLightPreset` + `LedIntensity` / `PadBoost` / `GoalLedBoost`; Tag: 3,0 / 1,0 / 1,0 (Pad/Pads/Torrahmen Tag identisch zu vorher); Nacht: 14,0 / 2,4 / 2,5.
  - Bodenplatte Tag `BFNightField`; `ApplyLighting` setzt `LedIntensity` am Boden-MID.
  - LED-Band im Torrahmen getaggt `BFNightGoalLed` (`SpawnTorMeshActor` liefert AActor*); `ApplyLighting` setzt `Color = Basis * GoalLedBoost` (Orange +X / Blau −X).
  - `G_BFPadBoost` aus Preset; `PulsePads`/`SetPadVisible` multiplizieren Pad-/Ringfarben und Glühsäulen-Intensität (nur bei Nacht > 1; Tag 1,0).
  - `ApplyLighting` findet jetzt 14 Actors (vorher 11: + Boden + 2 Torrahmen-LED).
  - Test `Settings.NightMode` um Tag-Defaults (3,0/1,0/1,0) und Nacht-Bedingungen erweitert.
- **Prüfung:** Build Succeeded; Autoshot Tag Exit 0 (FPS 142,65), Nacht Exit 0 (FPS 135,14), Bilder `G4_day_*` / `G4_night_*` neu: Tag mit blauen/orangen LED-Linien, Nacht deutlich hellere Feld-LEDs, Pads inkl. Glühsäulen und Torrahmen-LED; 14 Actors im Log. `physiktest.ps1` 79/79, `assetgate.ps1` OK, `nettest.ps1` PASS, Smoke Exit 0.

## Nachtrag 28.12.2026: Rampenübergang am Torpfosten (R) + Auto-Optik auf Hitbox (C)

### R – Sicht-Rampe am Torpfosten (Nutzerbild „Übergang besser modellieren“)
- **Ursache:** Die Boden-Wand-Rampe (FloorWallRamps) lief über GoalRampTaper bis |Y| = GoalHalfWidth spitz aus und durchdrang damit den Fuß des abgerundeten Torrahmens/LED-Bands (Rahmen-Außenkante = GoalHalfWidth + 80: Wi = GoalHalfWidth − 10, Band 90).
- **Lösung (nur Sichtgeometrie):** `BFArenaGeometry::BuildVisualFloorWallRamps()` – wie `Build().FloorWallRamps`, aber die Anfasung beginnt erst an der Rahmen-Außenkante |Y| = GoalHalfWidth + 80 (R = 0) und blendet über 64 uu weich in den Kollisionsradius ein (R_vis = R_coll × smoothstep((|Y| − (GoalHalfWidth+80))/64)); 11 Stationen, volle Höhe 256 bleibt ab |Y| ≥ GoalHalfWidth+144. `BFArena.cpp` nutzt sie für `BFArenaRampMesh`; Kollision/Export (`Build().FloorWallRamps`, `ExportRocketSimMesh`, RocketSim-Mesh) **unverändert** (Kollision 1996 Dreiecke, Sicht 2252 Dreiecke, Log `FloorWallRamps Kollision 1996 / Sicht 2252`).
- **Test:** neu `Blechfussball.Arena.VisualRampClearance` – Kollision erreicht GoalHalfWidth, Sicht-Rampe beginnt erst ab GoalHalfWidth + 80, volle Höhe 256 erhalten. `physiktest.ps1` 80/80.

### C – Auto-Sichtmodell auf die Octane-Hitbox (Nutzerbild „Optik stimmt nicht mit Hitbox überein“)
- **Ursache:** `rl_nah` skalierte das Stylized-Car-Modell einheitlich mit 0,7 (133 × 68,0 × 52,2) – die Octane-Hitbox ist aber 120,507 × 86,699 und reicht (relativ SimPos 1,425..40,085, Boden −17,01) bis 57,095 über Boden.
- **Lösung (nur Optik, keine Physik-/Hitbox-Änderung):** Profil `rl_nah` passt das Modell pro Achse ein (`BFConfig::BFCarVisualScale{X,Y,Z}Runtime`, `BFCarVisualScaleVectorRuntime`):
  - SX = 120,507 / 190 = 0,634247 (Länge 120,507; Mitte X 13,876 = Hitbox-Mitte),
  - SY = 86,699 / 97,2 = 0,891965 (Breite 86,699),
  - SZ = (OctaneHitboxMaxZ − OctaneFloorZ) / 74,51 = 57,095 / 74,51 = 0,766273 (Oberkante 57,095 über Boden, Unterkante bleibt auf dem Boden),
  - CenterZRuntime = 40,7·SZ + OctaneFloorZ = 14,177 (vorher 11,48).
  - `BFCarActor`: `BuildCarSection` mit Skalen-Vektor; Karosserie mit (SX,SY,SZ), Räder rund mit (SZ,SY,SZ), Radpositionen mit Skalen-Vektor, Naben/Flamme/Radspin/Dachhöhe mit Achs-Skalen; `BFCarVisualOffset`, Debug-Hitbox/-Räder weiter in echten Sim-Maßen. Profil `custom` unverändert (Einheitsmaßstab 1,1, CenterZ 27,76).
- **Tests:** `Camera.OrbitCenter` auf Fit-Werte umgestellt (Sicht-Skalen ergeben Hitbox-Maße, CenterZ-Formel, Unterkante auf Fahrfläche); custom weiter 1,1 / 27,76 mit Achs-Skalen 1,1.
- **Prüfung:** Build Succeeded; Autoshot mit `-bf.ShowHitbox=1` Exit 0 (FPS 140,17), Bilder `G4_carfit_kickoff.png`/`G4_carfit_drive.png`: Hitbox-Box umschließt die Karosserie eng; Log `SichtSkalen=0.634/0.892/0.766`, `Sicht-Rampen 2252 Dreiecke`; `physiktest.ps1` **80/80** (31 Messwerte unverändert), `assetgate.ps1` OK, `nettest.ps1` PASS, Smoke Exit 0.

## Nachtrag 28.12.2026: Pfostenfuß wie RL-Referenz (R2, eigene Modellierung)
- **Wunsch:** „mache den Pfosten unten am Boden wie auf dem Bild aus Rocket League. Nachahmen nicht nachmachen!“ – eigene Geometrie (keine RL-Assets/Daten), nur Sicht.
- **BFConfig:** `GoalFrameBand=90`, `GoalFrameCornerRadius=130`, `GoalFrameOuterY=GoalHalfWidth+80`, `GoalFrameFootRadius=130`, `GoalFrameFootOuterY=GoalHalfWidth+210 (1236,66825)`, `GoalFrameToeRadius=60`.
- **BuildGoalFrameMesh (BFArena.cpp):** untere Rahmen-Ecken neu als `AddBottomCorner(Sign)`: Innenbogen Radius 130 um (Wi−Ri, Ri) (unverändert), Außenkontur jetzt Flare-Radius 130 um (Wi+Band+FootR, FootR) von 270°→180° über 16 Segmente – die Außenkante landet bei Z=0 tangential auf dem Boden bei |Y| = GoalHalfWidth+210 (vorher lief die Außenkontur unter den Boden). Zusätzlich Front-Rundung (Toe, R=60) in X: für Z<60 wandert die Feldseite um Off(Z) nach vorn (Viertelkreisprofil, bei Z=0 tangential auf dem Rasen); Innen-/Außenflächen folgen der versetzten Frontkante. Damit läuft der Pfostenfuß weich nach außen in die Sicht-Rampe und nach vorn auf den Rasen aus.
- **BuildGoalFrameLedMesh:** LED-Band folgt der Front-Rundung mit Z-abhängiger Ebene (`LedX(Z)` = XPlane − Toe-Offset) und läuft dadurch bis auf den Boden (Z=0) am inneren Pfostenfuß; dort Anschluss an die orange/blaue LED-Torlinie der Feldtextur.
- **BFArenaGeometry (nur Sicht-Rampe):** `BuildVisualFloorWallRamps`-Anfasung startet jetzt an `GoalFrameFootOuterY` (GoalHalfWidth+210), Blend über 96 uu, 12 Schritte. Kollision/Export unverändert (`FloorWallRamps Kollision 1996`; Sicht 2380 Dreiecke). Test `Arena.VisualRampClearance` auf `GoalFrameFootOuterY` aktualisiert.
- **Prüfung:** Build Succeeded; Autoshot Tag Exit 0 (FPS 130,12), Bilder `G4_day_kickoff.png`/`G4_day_drive.png` neu, Ausschnitt `G4_goalpost_crop.png`: Pfostenfuß verbreitert sich zum Boden weich nach außen, geht tangential in Rasen/Rampe über, LED-Band folgt der Rundung bis auf den Boden (Anschluss an Boden-LED). `physiktest.ps1` **80/80** (31 Messwerte unverändert), `assetgate.ps1` OK, `nettest.ps1` PASS, Smoke Exit 0.
