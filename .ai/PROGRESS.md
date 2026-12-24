# Fortschritt

## 2026-12-22
- Recherche abgeschlossen:
  - REA `open_binary`: RocketLeague.exe = PE/x86_64, SHA-256 `5705f7d9…7bbf`. Ghidra über MCP zweimal gescheitert (Timeout 330 s; danach `execution_failure` bzw. `OutOfMemoryError` bei 2 GB Standardheap).
  - Ghidra über REA-CLI mit `GHIDRA_HEADLESS_MAXMEM=16G` erfolgreich: 90.546 Prozeduren, 63.164 Strings, 9 Segmente, Image-Basis `0x140000000`, keine PDB geladen. Stringsuche (Regex auf Spielbegriffe): 646 Treffer, u. a. `TAGame.GameEvent_Soccar_TA`, `ACarComponent_Boost_TA`, `ABall_TA`, `RespawnDelay`, `GetOvertime`, `EventDemolishedCar`; keine Zahlenwerte.
  - Subagent `developer` (lokal): Config-Dateien ausgewertet, `.upk`-Pakete ohne Klartext-Soccarwerte. Details in `docs/research.md`.
- Projekt `blechfussball/` angelegt (Godot 4.8, GDScript):
  - Simulation (Fahrzeug, Ball, Boost-Pads, Matchregeln inkl. Verlängerung, Demolition, Eigentore, Doppeltor-Schutz).
  - Lobby-Regeln und ENet-Netzwerk (Host autoritativ, Snapshots 30 Hz, Eingaben, Ping, Reconnect 30 s, Kick, Formatwechsel, Teamwechsel auch für Host).
  - 3D-Welt, HUD, Menü, Lobby-UI, Ergebnis-/Pause-Overlay, prozedurale Sounds, Ballkamera, Einstellungen.
  - Client-Vorhersage mit Abgleich, Glättung/Extrapolation.
- Tests ausgeführt (Godot 4.8.stable.official.6b1d9928d, Windows, headless):
  - Logik: 152 bestanden, 0 fehlgeschlagen.
  - Smoke (Welt/HUD/Lobby): SMOKE_OK.
  - Netzwerk-Harness: HARNESS_OK (120 Snapshots/4 s, Ping 7 ms, Client-Auto 7,75 m bewegt).
  - End-to-End Main-Flow: FLOW_OK (Tor, Ergebnis, Lobby, Revanche).
- Export-Presets „Windows Desktop“ und „Linux“ angelegt; von Godot erkannt, Export scheitert nur an fehlenden Export-Templates.
- Offen: Sichtprüfung im Fenster, echte Mehrspieler-Runde mit mehreren Rechnern, Gamepad, Audioausgabe, Linux-Build/Test, Export-Templates.

## 2026-12-22 (Erweiterung)
- Neu: Offline-Match gegen Bots (1v1–4v4, Schwierigkeit Leicht/Normal/Schwer, `bot_ai.gd`), Training (`training_sim.gd`: Freies Training, Schusstraining, Flankentraining), neues UI-Design (`ui_theme.gd`, Blau/Orange-Arena-Stil), Gamepad-Unterstützung mit Rohdaten-Fallback und Fokus-Navigation in Menüs; angeschlossenes „Xbox-Gaminggerät“ erkannt.
- Tests: Logik 174/174; Smoke `SMOKE_OK world/hud/lobby/menu`; Netzwerk- und End-to-End-Tests weiter grün; Lokalmodi `LOCAL_OK Training und Bots-Match laufen (Bot x 18.00 -> -11.75, Zustand playing)`.
- Offen: Sichtprüfung neuer UI und Gamepad im Fenster, Bots/Training im Fenster ausprobieren.

## 2026-12-22 (Werteabgleich + Physik-Integration)
- `physics_lab`: Werte auf dokumentierte RL-Werte umgestellt und Messkurven erneuert (Vergleichstabelle in `physics_lab/README.md`).
- Spiel: `src/physics/car_body.gd`, `src/physics/ball_body.gd`, `src/sim/physics_match.gd` (physikbasierte Matchsimulation mit Regeln/Pads/Demolition/Respawn/Snapshots). `Cfg` auf RL-Maße (102,4 × 81,92 × 20,44 m, Ball 0,9125 m, Auto-Hitbox 1,18 × 0,84 × 0,36 m).
- Host- und Bot-Matches laufen über PhysicsMatch; Clients rendern Snapshots ohne Vorhersage; Training weiterhin TrainingSim (Arcade).
- Alle 5 Testgruppen grün (Logik 174, Smoke, Netzwerk-Harness, End-to-End, Lokalmodi).

## 2026-12-23 (REA + Flip + Rampe + Quaternion)
- REA erneut: `inspect_file_strings` auf `.upk`-Paketen (GameInfo_Soccar_SF, ARC_Standard_Field) → nur komprimierte Daten; EXE-Ghidra nur Klassennamen. Werte bleiben dokumentiert (RLBot/RLGym/RocketSim).
- Flip: 360°-Drehung in 0,65 s (9,67 rad/s); Snapshot trägt Fahrzeug-Quaternion (c[12..15]) → Welt rendert Flips/Kippen korrekt (Slerp).
- Arena: 45°-Wandrampen (1,8 m) als Kollision + Optik; Stirnwände neben den Toren ausgespart.
- Tests: Logik 174, Trainingsmodi 10, Smoke, Netzwerk, End-to-End, Lokalmodi – alle grün (6 Gruppen).

## 2026-12-23 (Unreal-Port: NetTest bestanden)
- UE-5.9-C++-Projekt `app/`: Online-Lobby (Listen-Server, IP/UDP + Passwort), Bot-/Training Matches; headless Auto-Test-Flags `-autohost`, `-autojoin`, `-autobot`, `-autotrain`, `-abslog=`.
- **NetTest bestanden** (`app/tools/nettest.ps1`, Host + Client als getrennte Prozesse über 127.0.0.1): Client joinnt → `Server_JoinLobby` → Lobby=2 auf beiden Seiten; Client meldet `AutoTest Ende: Online=1 Lobby=2 NetMode=3` und endet selbstständig.
- Fixes heute: (1) Kamera-Pawn auf Clients nicht possessen (keine Netz-Autorität), sondern `SetViewTarget`; `BFCameraPawn::Tick` findet die lokale PC per Fallback und liest den Spielstand aus dem replizierten `GameState` — Possess-Warnung weg. (2) AutoJoin-Exit zustandsbasiert: Lobby≥2 im replizierten Zustand → 20 s halten (Host schreibt dann `HostTest ... Lobby=2`) → Exit; Zeit-Fallback 180 s statt starrer Frame 530 (Client lief teils mit ~1 fps). (3) nettest wertet das Maximum aller `HostTest`-Zeilen aus (Zähler fällt nach Client-Ende auf 1), Wartezeit 300 s.
- Known Nebenerscheinung: doppelter `Server_JoinLobby`-Send vor/nach Travel (serverseitig idempotent, Lobby bleibt 2); Editor-`-game`-Läufe langsam (~1–10 fps) → Tests zeit- statt framebasiert.
- Offen: Bot-/Training-AutoTests erneut fahren, Passwort-Ablehnung testen, LAN-Runde, Windows-/Linux-Packaging.

## 2026-12-23 (Unreal: Bot-Test gruen, Passwort-Headless-Test gebaut)
- Bot-Match-AutoTest bestanden (-autobot -AutoBotFormat=1 -AutoBotDifficulty=1): AutoTest Ende: Bot=1 State=2 NetMode=0, Exit 0. Lobby=2 ist beabsichtigt: `StartOfflineBotMatch` fuellt `LobbyPlayers` mit allen Teilnehmern (Spieler + Bot 1).
- Passwort-Test vorbereitet: CLI-Flags `AutoHostPassword=`/`AutoJoinPassword=`, neue Client-RPC `Client_JoinRejected` (setzt globales `G_BFJoinRejected`, überlebt den Kick-Travel), Server loggt `HostTest: Reject`, Client endet mit `AutoTest Ende: Rejected=1`; Re-Join-Schleife nach Kick verhindert. Editor-Ziel neu gebaut (Succeeded).
- Neues Skript `app/tools/pwdtest.ps1` (Port 7782): Phase 1 falsches Passwort -> Ablehnung erwartet; Phase 2 richtiges Passwort -> `Online=1`/`Lobby>=2`. Laeuft; Ergebnis folgt.
- **PwdTest bestanden** (`app/tools/pwdtest.ps1`, Port 7782): Host mit `-AutoHostPassword=geheim`; Client mit falschem Passwort wurde gekickt (Host loggt `HostTest: Reject`, Client endet mit `AutoTest Ende: Rejected=1`); frischer Client mit richtigem Passwort joinnte danach online (`Online=1`, `Lobby=2`).

## 2026-12-23 (Unreal: Training- und 2v2-Bot-AutoTests gruen)
- **Training-AutoTest bestanden** (`-autotrain`): `AutoTest Ende: Training=1 Bot=0 Online=0 Lobby=0 State=2 NetMode=0`, Exit 0.
- **Bot-2v2-AutoTest bestanden** (`-autobot -AutoBotFormat=2`): `AutoTest Ende: Training=0 Bot=1 Online=0 Lobby=4 State=2 NetMode=0`, Exit 0 (Lobby=4 = Spieler + 3 Bots, korrekt fuer 2v2).
- Hinweis: Screenshot brauchte zusaetzlich das Flag `-screenshot` (nur `-ScreenshotPath=` allein wird ignoriert); Sichtpruefung laeuft mit korrigierten Laeufen.
- Sichtpruefung (Headless-Screenshots 2560x1440): HUD (Score/Timer/Boost/Ballkamera/Tor-Meldung) und Bot-2v2-Ansicht (Auto, Boden, Waende) OK. Auffaellig: in manchen Laeufen (Training-Freeze, ein alter Bot-Shot) zeigt die Kamera zerstoerte Ansichten (Fast-schwarz, Wand-Slab/Wedge statt Innenraum) — wiederholt, kein Einzelfehler. `State=3` im 2v2-Log = GoalPause (korrekt nach Tor).
- Debug gebaut: `ABFCameraPawn::Tick` loggt alle 2 s Pos/Auto/Ball/BallCam/State (`CamTick`), um die kaputten Ansichten zu verifizieren; Lauf mit `-autotrain` laeuft.

## 2026-12-23 (Unreal: Arena-Geometrie-Fix + Sichtpruefung bestanden)
- **Ursache der zerstoerten Ansichten gefunden**: Arena-Teile wurden als nackter `AActor` gespawnnt — ohne Root-Component ging die Spawn-Transform verloren, alles stapelte sich im Weltursprung (Kamera flog durch gestapelte Geometrie). Fix in `BFArena.cpp`: Spawn als `AStaticMeshActor` (Root-Component aus Konstruktor), `FTransform` als Wert uebergeben.
- lighting: Sonne ohne Schatten (`SetCastShadows(false)`), Punktlichter auf Z=1800 (unter Decke 2044).
- Material-Faerbung: Laufzeit-Probe `GetVectorParameterDefaultValue` (`Materials/MaterialParameters.h`) findet den echten Farb-Parameter `Color` von `BasicShapeMaterial_Inst` (kein `K2_SetVectorParameterValue` in UE 5.9).
- **Sichtpruefung bestanden** (Screenshot 2560x1440, `-autotrain`): Boden, Waende, Tore (goldene Ringe), 34 Boost-Pads, Ball, HUD (Score/Timer/Boost/Ballkamera) und Beleuchtung korrekt; Log `train6.log`: alle Actors an richtigen Positionen (z. B. `BFBallActor_0 o=(0,0,93)`), `BuildArenaOnce: 93 Actors, 34 PadVisuals`.
- **Debug-Raeumung**: `CamTick`/`CamDbg`-Logging und farbcodierte Actor-Namen (`BFBoxNN_cRgGbB`) entfernt; Actor-Namen jetzt schlicht `BFBox%02d`/`BFCyl%02d`. Editor-Ziel neu gebaut (Succeeded, ~7 s), Smoke-Test `-autotrain` erneut gruen: `AutoTest Ende: Training=1 ... State=2`, Log `train7.log` ohne Debug-Ausgaben.

## 2026-12-23 (Unreal: Windows-Packaging erfolgreich + Shipping-Smoke-Test gruen)
- **Packaging-Lauf 3 erfolgreich** (`app/tools/package.ps1`, aufruf via `powershell -ExecutionPolicy Bypass -File`): RunUAT `BuildCookRun -clientconfig=Shipping -build -cook -stage -pak -archive` → `BUILD SUCCESSFUL`, ExitCode=0, ~3 min. Artefakt: `dist\Win64\` (Launcher `Blechfussball.exe` + `Blechfussball\Binaries\Win64\Blechfussball-Win64-Shipping.exe`).
- Vorherige Laufe scheiterten an: (1) `bUseLoggingInShipping`/`bOverrideBuildEnvironment` im Game-Target → LNK2001 gegen die vorgebauten No-Logging-Engine-Bibliotheken; beide Flags zurueckgenommen (Installed Engine laesst sich nicht mit Shipping-Logging neu bauen). (2) UHT-Include-Reihenfolge in `Blechfussball.cpp` (`Blechfussball.h` zuerst).
- **Shipping-Smoke-Test bestanden**: `Blechfussball-Win64-Shipping.exe -autotrain` → Probe-Datei enthaelt `START Bot=0 Train=1 Host=0 Join=0`, `FINISH AF=530 Training=1 Bot=0 Online=0 Lobby=0 State=2 NetMode=0`, `AFTER_REQUESTEXIT`; Exit 0.
- **Wichtig fuer sptere Tests**: Im gepackten Build loest `FPaths::ProjectSavedDir()` nach `%LOCALAPPDATA%\Blechfussball\Saved\` auf (nicht neben der EXE) — Probe-Datei dort suchen. Shipping hat kein Logging; Nachweis nur ueber die Probe-Datei.
- Auto-Test-Ausgang (Frame 530) schreibt jetzt zusaetzlich eine volle `FINISH`-State-Zeile in die Probe-Datei (vorher nur Log).
- Offen: prozedurale Audio, LAN-Mehrrechner-Tests, Linux-Build.

## 2026-12-24 (Unreal: Audio-Integration, Controller-Rewrite, Host-Port-Fix, Tests grün)
- Prozedurales Audio verdrahtet: `USoundWaveProcedural` (`UBFProcWave`) + `BFAudio_PlayFX` (transiente Actor/`UAudioComponent`-One-Shots), `UBFAudioComponent` delegiert; FX-Routing über `Client_PlayFX` aus `ABFGameMode::HandleEvents` (Tor/Demolition/Go/Beep/Pickup/Hit). `AudioExtensions`-Abhängigkeit für Link-Fehler behoben.
- `BFPlayerController.cpp` komplett neu geschrieben (war Stub): RPC-`_Implementation`s, Auto-Tests (`-autohost`/`-autojoin`/`-autobot`/`-autotrain`), Probe-Datei, Screenshot/Self-Test, Eingabe-Polling. `UBFBFHudWidget::UpdateHud` ergänzt.
- Host-Port-Bug behoben: `FURL` ignoriert `?port=` — jetzt Plain-Travel + `UWorld::Listen` mit explizitem `FURL.Port` in `BeginPlay` nach dem Travel (`InitListeningLobby`).
- `SetFormat` kickt überschüssige Spieler nicht mehr (bleiben in der Lobby, Teams neu verteilt, Ready zurückgesetzt).
- **NetTest bestanden** (`app/tools/nettest.ps1`, Port 7778): Host bindet UDP 7778, Client joinnt, `AutoTest Ende: Online=1 Lobby=2`, Client beendet sich selbstständig. AutoJoin-Erfolgs-/Exit-Pfad (`LobbyHoldTimer`) und `Client_JoinRejected`-Handling ergänzt.
- **PwdTest bestanden** (`app/tools/pwdtest.ps1`, Port 7782): falsches Passwort → `HostTest: Reject` + `Rejected=1`; richtiges Passwort → `Online=1`, `Lobby=2`.
- **Windows-Packaging neu gebaut** (`app/tools/package.ps1`): `BUILD SUCCESSFUL`, ExitCode=0, `dist\Win64`. Shipping-Smoke-Test `-autotrain` grün (Probe `%LOCALAPPDATA%\Blechfussball\Saved\bf_client_probe.txt`: `START autotrain → FINISH → AFTER_REQUESTEXIT`).
- Offen: hörbare Audio-Prüfung, echte LAN-Runde (mehrere Rechner, 2v2/3v3/4v4, Reconnect), Linux-Build/Test.

## 2026-12-24 (Menü-Klicks und Farben im Shipping-Build repariert)
- **Ursache Menü:** UBFMenuWidget/UBFBFHudWidget wurden per NewObject ohne Besitzer angelegt; GetOwningPlayer() lieferte nullptr, dadurch taten Start-/Lobby-Buttons nichts und HUD-Werte (Boost/Speed) blieben bei „--“/0. Fix: SetOwningPlayer(this) in BFPlayerController::BuildUI plus Fallback auf World->GetFirstPlayerController() in PCOf/HUD. Im neuen Paket: Training startet per Mausklick aus dem Hauptmenü, HUD zeigt Boost/Zeit korrekt.
- **Ursache Farben:** /Engine/BasicShapes/BasicShapeMaterial_Inst wird im Shipping nicht mitgekocht (nur per String geladen) → Paint() fiel auf graues Default-Material zurück. Fix: Arena/Ball/Auto nutzen /Engine/BasicShapes/BasicShapeMaterial (Color/Roughness direkt, Probe-Code entfernt). Screenshot im neuen Paket zeigt Team-/Boden-/Pad-Farben.
- Editor-Target gebaut (Succeeded), Windows-Shipping neu gepackt (package.ps1, BUILD SUCCESSFUL), Shipping-Smoke -autotrain grün (Probe START/FINISH/AFTER_REQUESTEXIT).

## 2026-12-24 (Graphics-Pass: Arena, Licht, Pads, Auto/Ball, HUD)
- Arena neu (`BFArena.cpp`): Mähstreifen, weiße Linien/Zentrumskreis, helle Wandpaneele mit Blau/Orange-Akzenten und goldener Oberkante, 45°-Ecken, Torrahmen/-Netze, türkisblauer Himmel + helle Deckenbalken, 3 Tribünen-Ebenen mit farbigen Zuschauerpunkten; HDR-Pads (klein cyan, groß gold) mit Ringen, Puls über `BFArena::PulsePads` aus GameMode-Tick. Auto: Spoiler, Stoßstangen, farbige Nabenkappen, dunkle Kabine, HDR-Boostflamme. Ball: heller Kern + zwei zyanfarbene HDR-Bänder. HUD/Menü: dunkelblaue `UBorder`-Panels, cyan/goldene Akzente, Boost unten rechts groß, Speed/Info unten links.
- **Schwarzes 3D-Bild behoben (zwei Ursachen):** (1) Die Himmelsebene (Z=3400) warf mit Sonnen-Schatten die ganze Arena in den Schatten → alle Arena-Visuals `CastShadow=false` (Schatten der Sonne bleiben für Auto/Ball an). (2) `BFCameraPawn::LookAtTarget` drehte den Pawn, aber der SpringArm (`bUsePawnControlRotation=false`) folgte nicht → jetzt `Boom->SetRelativeRotation(...)`. Zusätzlich Punktlichter `Movable`. Sonnen-Pitch −55° bestätigt (positiv = Licht von unten).
- Verifikation: Editor `-autotrain` Screenshot hell (mittlere Luminanz 141,5; Menü-Orbit 131,8), Shipping neu gepackt (`package.ps1` BUILD SUCCESSFUL), Shipping-Smoke `-autotrain` grün (Probe `START autotrain → FINISH → AFTER_REQUESTEXIT`).