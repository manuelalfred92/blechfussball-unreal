# Fortschritt

## 2026-12-22
- Recherche abgeschlossen:
  - REA `open_binary`: RocketLeague.exe = PE/x86_64, SHA-256 `5705f7d9â€¦7bbf`. Ghidra Ã¼ber MCP zweimal gescheitert (Timeout 330 s; danach `execution_failure` bzw. `OutOfMemoryError` bei 2 GB Standardheap).
  - Ghidra Ã¼ber REA-CLI mit `GHIDRA_HEADLESS_MAXMEM=16G` erfolgreich: 90.546 Prozeduren, 63.164 Strings, 9 Segmente, Image-Basis `0x140000000`, keine PDB geladen. Stringsuche (Regex auf Spielbegriffe): 646 Treffer, u. a. `TAGame.GameEvent_Soccar_TA`, `ACarComponent_Boost_TA`, `ABall_TA`, `RespawnDelay`, `GetOvertime`, `EventDemolishedCar`; keine Zahlenwerte.
  - Subagent `developer` (lokal): Config-Dateien ausgewertet, `.upk`-Pakete ohne Klartext-Soccarwerte. Details in `docs/research.md`.
- Projekt `blechfussball/` angelegt (Godot 4.8, GDScript):
  - Simulation (Fahrzeug, Ball, Boost-Pads, Matchregeln inkl. VerlÃ¤ngerung, Demolition, Eigentore, Doppeltor-Schutz).
  - Lobby-Regeln und ENet-Netzwerk (Host autoritativ, Snapshots 30 Hz, Eingaben, Ping, Reconnect 30 s, Kick, Formatwechsel, Teamwechsel auch fÃ¼r Host).
  - 3D-Welt, HUD, MenÃ¼, Lobby-UI, Ergebnis-/Pause-Overlay, prozedurale Sounds, Ballkamera, Einstellungen.
  - Client-Vorhersage mit Abgleich, GlÃ¤ttung/Extrapolation.
- Tests ausgefÃ¼hrt (Godot 4.8.stable.official.6b1d9928d, Windows, headless):
  - Logik: 152 bestanden, 0 fehlgeschlagen.
  - Smoke (Welt/HUD/Lobby): SMOKE_OK.
  - Netzwerk-Harness: HARNESS_OK (120 Snapshots/4 s, Ping 7 ms, Client-Auto 7,75 m bewegt).
  - End-to-End Main-Flow: FLOW_OK (Tor, Ergebnis, Lobby, Revanche).
- Export-Presets â€žWindows Desktopâ€œ und â€žLinuxâ€œ angelegt; von Godot erkannt, Export scheitert nur an fehlenden Export-Templates.
- Offen: SichtprÃ¼fung im Fenster, echte Mehrspieler-Runde mit mehreren Rechnern, Gamepad, Audioausgabe, Linux-Build/Test, Export-Templates.

## 2026-12-22 (Erweiterung)
- Neu: Offline-Match gegen Bots (1v1â€“4v4, Schwierigkeit Leicht/Normal/Schwer, `bot_ai.gd`), Training (`training_sim.gd`: Freies Training, Schusstraining, Flankentraining), neues UI-Design (`ui_theme.gd`, Blau/Orange-Arena-Stil), Gamepad-UnterstÃ¼tzung mit Rohdaten-Fallback und Fokus-Navigation in MenÃ¼s; angeschlossenes â€žXbox-GaminggerÃ¤tâ€œ erkannt.
- Tests: Logik 174/174; Smoke `SMOKE_OK world/hud/lobby/menu`; Netzwerk- und End-to-End-Tests weiter grÃ¼n; Lokalmodi `LOCAL_OK Training und Bots-Match laufen (Bot x 18.00 -> -11.75, Zustand playing)`.
- Offen: SichtprÃ¼fung neuer UI und Gamepad im Fenster, Bots/Training im Fenster ausprobieren.

## 2026-12-22 (Werteabgleich + Physik-Integration)
- `physics_lab`: Werte auf dokumentierte RL-Werte umgestellt und Messkurven erneuert (Vergleichstabelle in `physics_lab/README.md`).
- Spiel: `src/physics/car_body.gd`, `src/physics/ball_body.gd`, `src/sim/physics_match.gd` (physikbasierte Matchsimulation mit Regeln/Pads/Demolition/Respawn/Snapshots). `Cfg` auf RL-MaÃŸe (102,4 Ã— 81,92 Ã— 20,44 m, Ball 0,9125 m, Auto-Hitbox 1,18 Ã— 0,84 Ã— 0,36 m).
- Host- und Bot-Matches laufen Ã¼ber PhysicsMatch; Clients rendern Snapshots ohne Vorhersage; Training weiterhin TrainingSim (Arcade).
- Alle 5 Testgruppen grÃ¼n (Logik 174, Smoke, Netzwerk-Harness, End-to-End, Lokalmodi).

## 2026-12-23 (REA + Flip + Rampe + Quaternion)
- REA erneut: `inspect_file_strings` auf `.upk`-Paketen (GameInfo_Soccar_SF, ARC_Standard_Field) â†’ nur komprimierte Daten; EXE-Ghidra nur Klassennamen. Werte bleiben dokumentiert (RLBot/RLGym/RocketSim).
- Flip: 360Â°-Drehung in 0,65 s (9,67 rad/s); Snapshot trÃ¤gt Fahrzeug-Quaternion (c[12..15]) â†’ Welt rendert Flips/Kippen korrekt (Slerp).
- Arena: 45Â°-Wandrampen (1,8 m) als Kollision + Optik; StirnwÃ¤nde neben den Toren ausgespart.
- Tests: Logik 174, Trainingsmodi 10, Smoke, Netzwerk, End-to-End, Lokalmodi â€“ alle grÃ¼n (6 Gruppen).

## 2026-12-23 (Unreal-Port: NetTest bestanden)
- UE-5.9-C++-Projekt `app/`: Online-Lobby (Listen-Server, IP/UDP + Passwort), Bot-/Training Matches; headless Auto-Test-Flags `-autohost`, `-autojoin`, `-autobot`, `-autotrain`, `-abslog=`.
- **NetTest bestanden** (`app/tools/nettest.ps1`, Host + Client als getrennte Prozesse Ã¼ber 127.0.0.1): Client joinnt â†’ `Server_JoinLobby` â†’ Lobby=2 auf beiden Seiten; Client meldet `AutoTest Ende: Online=1 Lobby=2 NetMode=3` und endet selbststÃ¤ndig.
- Fixes heute: (1) Kamera-Pawn auf Clients nicht possessen (keine Netz-AutoritÃ¤t), sondern `SetViewTarget`; `BFCameraPawn::Tick` findet die lokale PC per Fallback und liest den Spielstand aus dem replizierten `GameState` â€” Possess-Warnung weg. (2) AutoJoin-Exit zustandsbasiert: Lobbyâ‰¥2 im replizierten Zustand â†’ 20 s halten (Host schreibt dann `HostTest ... Lobby=2`) â†’ Exit; Zeit-Fallback 180 s statt starrer Frame 530 (Client lief teils mit ~1 fps). (3) nettest wertet das Maximum aller `HostTest`-Zeilen aus (ZÃ¤hler fÃ¤llt nach Client-Ende auf 1), Wartezeit 300 s.
- Known Nebenerscheinung: doppelter `Server_JoinLobby`-Send vor/nach Travel (serverseitig idempotent, Lobby bleibt 2); Editor-`-game`-LÃ¤ufe langsam (~1â€“10 fps) â†’ Tests zeit- statt framebasiert.
- Offen: Bot-/Training-AutoTests erneut fahren, Passwort-Ablehnung testen, LAN-Runde, Windows-/Linux-Packaging.

## 2026-12-23 (Unreal: Bot-Test gruen, Passwort-Headless-Test gebaut)
- Bot-Match-AutoTest bestanden (-autobot -AutoBotFormat=1 -AutoBotDifficulty=1): AutoTest Ende: Bot=1 State=2 NetMode=0, Exit 0. Lobby=2 ist beabsichtigt: `StartOfflineBotMatch` fuellt `LobbyPlayers` mit allen Teilnehmern (Spieler + Bot 1).
- Passwort-Test vorbereitet: CLI-Flags `AutoHostPassword=`/`AutoJoinPassword=`, neue Client-RPC `Client_JoinRejected` (setzt globales `G_BFJoinRejected`, Ã¼berlebt den Kick-Travel), Server loggt `HostTest: Reject`, Client endet mit `AutoTest Ende: Rejected=1`; Re-Join-Schleife nach Kick verhindert. Editor-Ziel neu gebaut (Succeeded).
- Neues Skript `app/tools/pwdtest.ps1` (Port 7782): Phase 1 falsches Passwort -> Ablehnung erwartet; Phase 2 richtiges Passwort -> `Online=1`/`Lobby>=2`. Laeuft; Ergebnis folgt.
- **PwdTest bestanden** (`app/tools/pwdtest.ps1`, Port 7782): Host mit `-AutoHostPassword=geheim`; Client mit falschem Passwort wurde gekickt (Host loggt `HostTest: Reject`, Client endet mit `AutoTest Ende: Rejected=1`); frischer Client mit richtigem Passwort joinnte danach online (`Online=1`, `Lobby=2`).

## 2026-12-23 (Unreal: Training- und 2v2-Bot-AutoTests gruen)
- **Training-AutoTest bestanden** (`-autotrain`): `AutoTest Ende: Training=1 Bot=0 Online=0 Lobby=0 State=2 NetMode=0`, Exit 0.
- **Bot-2v2-AutoTest bestanden** (`-autobot -AutoBotFormat=2`): `AutoTest Ende: Training=0 Bot=1 Online=0 Lobby=4 State=2 NetMode=0`, Exit 0 (Lobby=4 = Spieler + 3 Bots, korrekt fuer 2v2).
- Hinweis: Screenshot brauchte zusaetzlich das Flag `-screenshot` (nur `-ScreenshotPath=` allein wird ignoriert); Sichtpruefung laeuft mit korrigierten Laeufen.
- Sichtpruefung (Headless-Screenshots 2560x1440): HUD (Score/Timer/Boost/Ballkamera/Tor-Meldung) und Bot-2v2-Ansicht (Auto, Boden, Waende) OK. Auffaellig: in manchen Laeufen (Training-Freeze, ein alter Bot-Shot) zeigt die Kamera zerstoerte Ansichten (Fast-schwarz, Wand-Slab/Wedge statt Innenraum) â€” wiederholt, kein Einzelfehler. `State=3` im 2v2-Log = GoalPause (korrekt nach Tor).
- Debug gebaut: `ABFCameraPawn::Tick` loggt alle 2 s Pos/Auto/Ball/BallCam/State (`CamTick`), um die kaputten Ansichten zu verifizieren; Lauf mit `-autotrain` laeuft.

## 2026-12-23 (Unreal: Arena-Geometrie-Fix + Sichtpruefung bestanden)
- **Ursache der zerstoerten Ansichten gefunden**: Arena-Teile wurden als nackter `AActor` gespawnnt â€” ohne Root-Component ging die Spawn-Transform verloren, alles stapelte sich im Weltursprung (Kamera flog durch gestapelte Geometrie). Fix in `BFArena.cpp`: Spawn als `AStaticMeshActor` (Root-Component aus Konstruktor), `FTransform` als Wert uebergeben.
- lighting: Sonne ohne Schatten (`SetCastShadows(false)`), Punktlichter auf Z=1800 (unter Decke 2044).
- Material-Faerbung: Laufzeit-Probe `GetVectorParameterDefaultValue` (`Materials/MaterialParameters.h`) findet den echten Farb-Parameter `Color` von `BasicShapeMaterial_Inst` (kein `K2_SetVectorParameterValue` in UE 5.9).
- **Sichtpruefung bestanden** (Screenshot 2560x1440, `-autotrain`): Boden, Waende, Tore (goldene Ringe), 34 Boost-Pads, Ball, HUD (Score/Timer/Boost/Ballkamera) und Beleuchtung korrekt; Log `train6.log`: alle Actors an richtigen Positionen (z. B. `BFBallActor_0 o=(0,0,93)`), `BuildArenaOnce: 93 Actors, 34 PadVisuals`.
- **Debug-Raeumung**: `CamTick`/`CamDbg`-Logging und farbcodierte Actor-Namen (`BFBoxNN_cRgGbB`) entfernt; Actor-Namen jetzt schlicht `BFBox%02d`/`BFCyl%02d`. Editor-Ziel neu gebaut (Succeeded, ~7 s), Smoke-Test `-autotrain` erneut gruen: `AutoTest Ende: Training=1 ... State=2`, Log `train7.log` ohne Debug-Ausgaben.

## 2026-12-23 (Unreal: Windows-Packaging erfolgreich + Shipping-Smoke-Test gruen)
- **Packaging-Lauf 3 erfolgreich** (`app/tools/package.ps1`, aufruf via `powershell -ExecutionPolicy Bypass -File`): RunUAT `BuildCookRun -clientconfig=Shipping -build -cook -stage -pak -archive` â†’ `BUILD SUCCESSFUL`, ExitCode=0, ~3 min. Artefakt: `dist\Win64\` (Launcher `Blechfussball.exe` + `Blechfussball\Binaries\Win64\Blechfussball-Win64-Shipping.exe`).
- Vorherige Laufe scheiterten an: (1) `bUseLoggingInShipping`/`bOverrideBuildEnvironment` im Game-Target â†’ LNK2001 gegen die vorgebauten No-Logging-Engine-Bibliotheken; beide Flags zurueckgenommen (Installed Engine laesst sich nicht mit Shipping-Logging neu bauen). (2) UHT-Include-Reihenfolge in `Blechfussball.cpp` (`Blechfussball.h` zuerst).
- **Shipping-Smoke-Test bestanden**: `Blechfussball-Win64-Shipping.exe -autotrain` â†’ Probe-Datei enthaelt `START Bot=0 Train=1 Host=0 Join=0`, `FINISH AF=530 Training=1 Bot=0 Online=0 Lobby=0 State=2 NetMode=0`, `AFTER_REQUESTEXIT`; Exit 0.
- **Wichtig fuer sptere Tests**: Im gepackten Build loest `FPaths::ProjectSavedDir()` nach `%LOCALAPPDATA%\Blechfussball\Saved\` auf (nicht neben der EXE) â€” Probe-Datei dort suchen. Shipping hat kein Logging; Nachweis nur ueber die Probe-Datei.
- Auto-Test-Ausgang (Frame 530) schreibt jetzt zusaetzlich eine volle `FINISH`-State-Zeile in die Probe-Datei (vorher nur Log).
- Offen: prozedurale Audio, LAN-Mehrrechner-Tests, Linux-Build.

## 2026-12-24 (Unreal: Audio-Integration, Controller-Rewrite, Host-Port-Fix, Tests grÃ¼n)
- Prozedurales Audio verdrahtet: `USoundWaveProcedural` (`UBFProcWave`) + `BFAudio_PlayFX` (transiente Actor/`UAudioComponent`-One-Shots), `UBFAudioComponent` delegiert; FX-Routing Ã¼ber `Client_PlayFX` aus `ABFGameMode::HandleEvents` (Tor/Demolition/Go/Beep/Pickup/Hit). `AudioExtensions`-AbhÃ¤ngigkeit fÃ¼r Link-Fehler behoben.
- `BFPlayerController.cpp` komplett neu geschrieben (war Stub): RPC-`_Implementation`s, Auto-Tests (`-autohost`/`-autojoin`/`-autobot`/`-autotrain`), Probe-Datei, Screenshot/Self-Test, Eingabe-Polling. `UBFBFHudWidget::UpdateHud` ergÃ¤nzt.
- Host-Port-Bug behoben: `FURL` ignoriert `?port=` â€” jetzt Plain-Travel + `UWorld::Listen` mit explizitem `FURL.Port` in `BeginPlay` nach dem Travel (`InitListeningLobby`).
- `SetFormat` kickt Ã¼berschÃ¼ssige Spieler nicht mehr (bleiben in der Lobby, Teams neu verteilt, Ready zurÃ¼ckgesetzt).
- **NetTest bestanden** (`app/tools/nettest.ps1`, Port 7778): Host bindet UDP 7778, Client joinnt, `AutoTest Ende: Online=1 Lobby=2`, Client beendet sich selbststÃ¤ndig. AutoJoin-Erfolgs-/Exit-Pfad (`LobbyHoldTimer`) und `Client_JoinRejected`-Handling ergÃ¤nzt.
- **PwdTest bestanden** (`app/tools/pwdtest.ps1`, Port 7782): falsches Passwort â†’ `HostTest: Reject` + `Rejected=1`; richtiges Passwort â†’ `Online=1`, `Lobby=2`.
- **Windows-Packaging neu gebaut** (`app/tools/package.ps1`): `BUILD SUCCESSFUL`, ExitCode=0, `dist\Win64`. Shipping-Smoke-Test `-autotrain` grÃ¼n (Probe `%LOCALAPPDATA%\Blechfussball\Saved\bf_client_probe.txt`: `START autotrain â†’ FINISH â†’ AFTER_REQUESTEXIT`).
- Offen: hÃ¶rbare Audio-PrÃ¼fung, echte LAN-Runde (mehrere Rechner, 2v2/3v3/4v4, Reconnect), Linux-Build/Test.

## 2026-12-24 (MenÃ¼-Klicks und Farben im Shipping-Build repariert)
- **Ursache MenÃ¼:** UBFMenuWidget/UBFBFHudWidget wurden per NewObject ohne Besitzer angelegt; GetOwningPlayer() lieferte nullptr, dadurch taten Start-/Lobby-Buttons nichts und HUD-Werte (Boost/Speed) blieben bei â€ž--â€œ/0. Fix: SetOwningPlayer(this) in BFPlayerController::BuildUI plus Fallback auf World->GetFirstPlayerController() in PCOf/HUD. Im neuen Paket: Training startet per Mausklick aus dem HauptmenÃ¼, HUD zeigt Boost/Zeit korrekt.
- **Ursache Farben:** /Engine/BasicShapes/BasicShapeMaterial_Inst wird im Shipping nicht mitgekocht (nur per String geladen) â†’ Paint() fiel auf graues Default-Material zurÃ¼ck. Fix: Arena/Ball/Auto nutzen /Engine/BasicShapes/BasicShapeMaterial (Color/Roughness direkt, Probe-Code entfernt). Screenshot im neuen Paket zeigt Team-/Boden-/Pad-Farben.
- Editor-Target gebaut (Succeeded), Windows-Shipping neu gepackt (package.ps1, BUILD SUCCESSFUL), Shipping-Smoke -autotrain grÃ¼n (Probe START/FINISH/AFTER_REQUESTEXIT).

## 2026-12-24 (Graphics-Pass: Arena, Licht, Pads, Auto/Ball, HUD)
- Arena neu (`BFArena.cpp`): MÃ¤hstreifen, weiÃŸe Linien/Zentrumskreis, helle Wandpaneele mit Blau/Orange-Akzenten und goldener Oberkante, 45Â°-Ecken, Torrahmen/-Netze, tÃ¼rkisblauer Himmel + helle Deckenbalken, 3 TribÃ¼nen-Ebenen mit farbigen Zuschauerpunkten; HDR-Pads (klein cyan, groÃŸ gold) mit Ringen, Puls Ã¼ber `BFArena::PulsePads` aus GameMode-Tick. Auto: Spoiler, StoÃŸstangen, farbige Nabenkappen, dunkle Kabine, HDR-Boostflamme. Ball: heller Kern + zwei zyanfarbene HDR-BÃ¤nder. HUD/MenÃ¼: dunkelblaue `UBorder`-Panels, cyan/goldene Akzente, Boost unten rechts groÃŸ, Speed/Info unten links.
- **Schwarzes 3D-Bild behoben (zwei Ursachen):** (1) Die Himmelsebene (Z=3400) warf mit Sonnen-Schatten die ganze Arena in den Schatten â†’ alle Arena-Visuals `CastShadow=false` (Schatten der Sonne bleiben fÃ¼r Auto/Ball an). (2) `BFCameraPawn::LookAtTarget` drehte den Pawn, aber der SpringArm (`bUsePawnControlRotation=false`) folgte nicht â†’ jetzt `Boom->SetRelativeRotation(...)`. ZusÃ¤tzlich Punktlichter `Movable`. Sonnen-Pitch âˆ’55Â° bestÃ¤tigt (positiv = Licht von unten).
- Verifikation: Editor `-autotrain` Screenshot hell (mittlere Luminanz 141,5; MenÃ¼-Orbit 131,8), Shipping neu gepackt (`package.ps1` BUILD SUCCESSFUL), Shipping-Smoke `-autotrain` grÃ¼n (Probe `START autotrain â†’ FINISH â†’ AFTER_REQUESTEXIT`).
## 2026-12-24 (Graphics-Pass 2: Himmel/Dach, Belichtung, HUD-Layout, Menue-Panel, Ball)
- **Himmel/Dach:** Oben war im Menue die graue Wand (Orbit-Kamera Z=1500 blickte zu steil), im Spiel schwarzes Void (Himmelsebene 7500x6500 zu klein) plus unbeleuchtete Unterseiten (Punktlichter nur 60 m Radius). Fix in `BFArena.cpp`: Himmelsebene 120000x120000, Bounce-Fill (Pitch +90) fuer Unterseiten, zwei schraege Fuellsuns fuer Waende/Tribuenen (treffen den Boden nicht), HDR-Tuerkis `SkyCol(0.20,2.05,2.70)`, `CeilCol(1.00,1.05,1.10)`, hellere Tribuenen. `BFCameraPawn.cpp`: Menue-Orbit Center Z=800 (Kamera Z=1500 unveraendert).
- **Belichtung:** Auto-Exposure war trotz `r.DefaultFeature.AutoExposure=0` aktiv und im 120-Frame-Shot nicht konvergiert (Menue dunkel, Training weiss). Jetzt feste EV100-Belichtung per PostProcessVolume (`AutoExposureMinBrightness = AutoExposureMaxBrightness = 1.5`), Bloom 0.20/Threshold 1.3.
- **HUD (`BFBFHudWidget.cpp`):** Ursache Clipping war Slate-Semantik: bei nicht gedehnten Ankern sind `FMargin.Right/Bottom` Breite/Hoehe, nicht rechte/untere Kante (DPI-Scale 1.333 -> logisch 1920x1080). Alle Slots (Top-Panel 750..1170x8..118, Score/Zeit/Title, Boost-Panel rechts unten, Boost-Text/-Balken, Info/Speed links unten) neu gesetzt. Im Trainings-Screenshot geprueft: Boost-Text+Balken 2136..2517 px vollstaendig im Panel (24 px Rand), nichts abgeschnitten.
- **Menue-Panel:** `MakePanel` per `SetAutoSize(true)` kompakt (y ca. 437..1020 px statt 256..1184 px).
- **Ball:** `BFBallActor.cpp` Kern `(1.15,1.15,1.15)`, Cyan-Baender unveraendert; Screenshot zeigt helle Weiss-/Cyan-Werte (155..228). `SetOwningPlayer`- und `BasicShapeMaterial`-Fixes unveraendert vorhanden.
- Verifikation: Editor-Target Succeeded; Screenshots `app/shots/menu8.png` (Mittel 124,3, DarkFrac 0,5 %) und `app/shots/train8.png` (Mittel 126,2, DarkFrac 0,1 %), obere Baender tuerkis/hell statt schwarz, numerisch geprueft (`app/shots/analyze.ps1`). Windows-Shipping neu gepackt (`package.ps1` BUILD SUCCESSFUL), Shipping-Smoke `-autotrain` gruen (Probe `%LOCALAPPDATA%\Blechfussball\Saved\bf_client_probe.txt`: `START autotrain -> FINISH -> AFTER_REQUESTEXIT`, Exit 0).

## 2026-12-24 (Pad-Optik verkleinert + Wandfuss-Rampen)
- **Boost-Pads:** Darstellung nutzte die Pickup-Radien (144/208 cm) direkt als sichtbaren Radius plus 1,45-fachen Ring – Pads wirkten dadurch riesig. Neu: BFConfig::PadSmallVisualRadius=62, PadBigVisualRadius=110 (wie Godot-Referenz/RL-Optik), Ringe 1,35x/1,30x, flachere Hoehe (18/26 cm). **Pickup-Radien in der Simulation unveraendert** (144/208).
- **Arena:** 45-Grad-Wandfuss-Rampen an Seitenwaenden und Stirnwaenden ausserhalb der Tore als Optik ergaenzt (BFArena.cpp, wie Godot/RL-Uebergang).
- Verifikation: Editor-Target Succeeded; Shipping neu gepackt (BUILD SUCCESSFUL, 14:52); Menue-Screenshot zeigt deutlich kleinere Pads und Rampen; Shipping-Smoke -autotrain gruen (START/FINISH/AFTER_REQUESTEXIT).
## 2026-12-24 (Räder, Fahrzeugproportionen, Ballphysik)
- **Räder:** Rollen jetzt um die Radachse (Y/Pitch) statt um X; Vorzeichen aus der vorwärts gerichteten Geschwindigkeit (vorwärts/rückwärts korrekt). Räder als runde Zylinder (Radius 14 cm, Breite 12 cm) mit sichtbaren Naben; Karosserie flacher, Kabine rund (Kugel), Stoßstangen als Zylinder.
- **Proportionen:** CarRestOffset von 42 auf 18 cm (halbe Fahrzeughöhe) korrigiert – Fahrzeug schwebt nicht mehr über dem Boden, Räder stehen auf Z0; Verhältnis Auto/Boost-Pads stimmt jetzt.
- **Ballphysik:** Gravitation auf dokumentierte RL-Werte 650 uu/s² (statt 980), Luftwiderstand 0.0305/s, Rollreibung 60 cm/s², ruhigeres Ausrollen/Bounce-Ausklang; 45°-Ecken/Wände/Tore weiter mit Restitution 0.6. Auto-Ball-Kollision von Kugel-Näherung auf orientierte Box (118×84×36 cm, yaw) umgestellt; Schuss-/Boost-Bonus beibehalten.
- **Balloptik:** Kern hellweiß (0.92/0.96/1.0), Cyan-Bänder (0.08/0.62/0.86) dünner – Ball nicht mehr schwarz; Rollrotation aus Geschwindigkeit.
- Verifikation: Editor-Build Succeeded; Shipping neu gepackt (BUILD SUCCESSFUL); -autotrain-Smoke grün; Screenshot zeigt hellen Ball mit Cyan-Band und stimmige Pad-Größen.
- **Kleinfixes:** NameTag zeigt Spielernamen statt Platzhaltertext (SpawnMatchActors setzt Text nach BeginPlay); CheckTrainingGoal zaehlt im freien Training nur noch einmal pro Tor (TrainingShotDone wird beim Ball-Reset zurueckgesetzt).