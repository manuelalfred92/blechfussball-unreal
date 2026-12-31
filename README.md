# Blechfussball

Eigenständiges 3D-Blechfußball-Spiel mit Godot 4.8 (GDScript): klassischer Standard-Blechfußball (Soccar) für **1v1, 2v2, 3v3 und 4v4**. Online wird ausschließlich über einen **Host (Listen-Server)** gespielt – kein Matchmaking, kein dedizierter Server, keine externen Dienste. Zielplattformen: **Windows und Linux** (64 Bit).

> Eigenständiges Projekt: eigener Name, eigene Optik, eigene Werte und prozedural erzeugte Sounds. Es wurden keine Assets, Modelle, Sounds oder Code aus Rocket League übernommen. Die lokale Rocket-League-Installation diente nur als Recherchequelle (siehe `docs/research.md`).

---

## Download (Alpha)

**Aktuelle Alpha – Windows (64 Bit):** [Blechfussball-Alpha-Win64.zip](https://github.com/manuelalfred92/blechfussball-unreal/releases/download/v0.1.9-alpha/Blechfussball-Alpha-Win64.zip) (ca. 493 MB) – entpacken und `Blechfussball.exe` starten.
**Aktuelle Alpha – Linux (x86_64):** [Blechfussball-Alpha-Linux-x64.tar.gz](https://github.com/manuelalfred92/blechfussball-unreal/releases/download/v0.1.9-alpha/Blechfussball-Alpha-Linux-x64.tar.gz) (ca. 517 MB) – entpacken und im Ordner `Blechfussball-Alpha-Linux-x64` `./Blechfussball.sh` starten.
**Linux – Debian/Ubuntu (amd64):** [blechfussball_0.1.9-alpha1_amd64.deb](https://github.com/manuelalfred92/blechfussball-unreal/releases/download/v0.1.9-alpha/blechfussball_0.1.9-alpha1_amd64.deb) (ca. 481 MB) – `sudo apt install ./blechfussball_0.1.9-alpha1_amd64.deb`, Start über `blechfussball` oder „Blechfussball“ im Anwendungsmenü.
**Linux – AppImage (x86_64):** [Blechfussball-Alpha-x86_64.AppImage](https://github.com/manuelalfred92/blechfussball-unreal/releases/download/v0.1.9-alpha/Blechfussball-Alpha-x86_64.AppImage) (ca. 500 MB) – `chmod +x` und starten (braucht FUSE; sonst `--appimage-extract-and-run` anhängen).

Alle Builds: [Releases](https://github.com/manuelalfred92/blechfussball-unreal/releases).

- Neu in v0.1.9-alpha: Vier neue selbst entworfene Autos – Mammut, Büffel, Elch und Skorpion – jetzt 14 wählbare Modelle, mit eigenen Trefferflächen je Auto, heller Garage, Stadion mit Schatten und schärferen Texturen (Himmel 8K, Lederball 4K); Protokollversion 7.
- Aus v0.1.8-alpha: Grafikmenü (Einstellungen → Grafik: Auflösung 1080p/1440p/4K, FPS-Limit 60/100/120/240, TSR-Stufen Qualität/Ausgewogen/Leistung, Detailstufe der Rasenhalme, Raytracing in vier Stufen Hoch/Mittel/Niedrig/AUS mit Standard AUS); Shader Model 6 unter DirectX 12 (ca. 8–15 % mehr FPS; DirectX 11 mit Shader Model 5 bleibt als Rückfall für Grafikkarten ohne SM6); neue Arena-Optik (Rasenhalme, im Material berechnete Feldlinien, Sichtbeton, breitere und hellere leuchtende Außenlinien); neues eigenes Auto „Keiler“ (10 wählbare Modelle).
- Aus v0.1.7-alpha: zwei wählbare Bälle – eigener Blechball und CC0-Lederball (Menü bei Bots, Hosten und Training; online bestimmt der Host, Protokoll 6). Der frühere Ball ohne Lizenzdatei ist entfernt.
- Aus v0.1.6-alpha: Boden-Wand-Rundung läuft um die Torpfosten ins Tor (Optik und Fahrfläche gleich), geschlossene Lücken in den oberen Torecken, überarbeitete Auto-Optik (Klarlack, neues Standard-Auto) und HUD/Menüs.
- Aus v0.1.5-alpha: Garage-Seite mit großer 3D-Vorschau des gewählten Autos (Name, „Vorheriges/Nächstes Auto“, Drehen per Knopf oder Pfeiltasten). Aus v0.1.4-alpha enthalten: Arena wieder auf Originalmaß (Rocket League) mit 45°-Ecken und exaktem Tor; Ball-/Wandkamera mit sichtbaren Kamerawerten, Kamera-Untermenü (Steifheit, Schwenk, Übergang, Wackeln), Kamera ohne Versatz bei Tempo und Flips; rechter Stick schwenkt die Kamera, Air-Roll auf X; Mausbelegung (#1), Zerstörung umschaltbar (#2), Namensschild-Größe (#3).
- Die Alpha-Builds sind das Unreal-Engine-5.9-Projekt in `app/` (Physik auf RocketSim-Basis). Der Linux-Build wird auf Windows cross-kompiliert (x86_64); Startprobe in WSL (Ubuntu): 15-25 s ohne Absturz für tar.gz, entpacktes .deb und AppImage (`--appimage-extract-and-run`). Kein Test auf einem echten Linux-Desktop.
- Die übrige README beschreibt das Godot-4.8-Referenzprojekt im Wurzelverzeichnis (`src/`).

---

## Status auf einen Blick

| Bereich | Stand |
|---|---|
| Spiellogik (Fahrzeug, Ball, Boost, Tore, Zeit, Verlängerung, Demolition) | implementiert, 174 automatisierte Prüfungen bestanden |
| **Physikmodell (Rigid Body, Radaufhängung, Wand-/Deckenfahren)** | in `src/physics/` + `src/sim/physics_match.gd`; Host-, Bot- und Trainings-Matches nutzen es, Werte an dokumentierte RL-Werte angeglichen (siehe `physics_lab/README.md`) |
| **Arena-Maße** | 102,4 × 81,92 × 20,44 m, Tor 17,855 × 6,428 × 8,8 m (RL-Werte), 45°-Ecken (|X|+|Z| = 80,64 m) |
| **Boost-Pads** | RL-Positionen: 6 große (4 Ecken + 2 Seitenlinien) und 28 kleine Pads; Aufnahmeradien 2,08 / 1,44 m, Höhen 1,68 / 1,65 m |
| **Anstoßpunkte** | RL-Anstoßpunkte (±25,6/±20,48; ±38,4; 46,08 m) je Teamgröße |
| **Training** | läuft auf dem Physikmodell (`physics_training.gd`: frei, Schuss, Flanke) |
| **Client-Vorhersage** | derzeit deaktiviert (Snapshot-Interpolation) |
| Lobby (Formate 1v1–4v4, Teams, Bereitschaft, Kick, Formatwechsel, Teamwechsel) | implementiert, geprüft |
| Netzwerk (ENet Listen-Server, direkter Beitritt per IP/Port, Passwort optional) | implementiert, Zwei-Prozess-Tests bestanden |
| Client-Vorhersage, Abgleich, Interpolation/Extrapolation | implementiert |
| **Offline: Match gegen Bots** (1v1–4v4, Schwierigkeit Leicht/Normal/Schwer) | implementiert, Logik- und Main-Test bestanden |
| **Offline: Training** (Freies Training, Schusstraining, Flankentraining) | implementiert, Logik- und Main-Test bestanden |
| **Gamepad** (Xbox-kompatibel, auch direkter Rohdaten-Fallback, Menü-Fokus) | implementiert; angeschlossenes „Xbox-Gaminggerät“ wird erkannt, Bedienung im Fenster noch nicht sichtgeprüft |
| HUD, Menü, Lobby-UI, Ergebnisbildschirm, Pause, Ballkamera, Einstellungen | implementiert, headless-Smoke-Test bestanden; neues Arena-Design (Blau/Orange) |
| 3D-Welt (Arena, Fahrzeuge, Ball, Pads, Effekte) | implementiert, headless-Smoke-Test bestanden |
| Sichtprüfung im Fenster (Optik, Bediengefühl, Maus/Tastatur/Gamepad) | **nicht durchgeführt** (nur headless getestet) |
| Export-Pakete Windows/Linux | Presets vorhanden und erkannt; **Export-Templates fehlen**, daher kein Paket gebaut/getestet |
| Linux-Build/Test | **nicht ausgeführt** (Entwicklungsumgebung ist Windows) |

---

## Voraussetzungen

- **Godot 4.8 Standard** (GDScript, kein C#). Getestet mit `Godot_v4.8-stable_win64` (Konsole: `Godot_v4.8-stable_win64_console.exe`).
- Keine Plugins, Addons oder externen Bibliotheken. ENet-Mehrspieler ist in Godot enthalten.
- Kein Epic-, Steam- oder sonstiger Account nötig.

## Starten

```powershell
# Projekt direkt starten (Godot im PATH oder vollständigen Pfad angeben)
godot --path blechfussball
```

Alternativ `blechfussball/project.godot` im Godot-Editor öffnen und **F5** drücken. Hauptszene ist `res://src/main.tscn`.

---

## Hosten und Beitreten

1. **Spielername** eingeben.
2. **Hosten**: Format (1v1 / 2v2 / 3v3 / 4v4), UDP-Port (Standard `7777`) und optional ein Passwort wählen, dann **„Spiel hosten“**.
3. **Beitreten**: IP-Adresse oder Hostname, Port und ggf. Passwort eingeben, dann **„Beitreten“**. Im LAN genügt die lokale IP des Hosts; auf demselben Rechner `127.0.0.1`.

Regeln:
- Ein Match startet nur, wenn **alle Plätze des Formats mit Menschen besetzt** sind, beide Teams gleich groß sind und **alle Clients bereit** sind. Es gibt keine Bots.
- Der Host kann Format ändern, Spieler entfernen (Kick), das Match starten, nach dem Match eine Revanche starten oder in die Lobby zurückkehren.
- Clients können Team wechseln (wenn Platz ist) und ihren Bereit-Status setzen; ein Teamwechsel setzt die Bereitschaft zurück.
- Nach einem Tor: Toranzeige, Torpause, Anstoß mit Countdown. Bei Gleichstand nach 5 Minuten folgt Verlängerung mit Golden Goal.
- Verlässt der Host oder bricht die Verbindung ab, erhalten Clients eine Meldung und landen im Hauptmenü.
- Ein getrennter Spieler kann innerhalb von **30 Sekunden** mit gleichem Namen seinen Platz wieder einnehmen; danach wird der Platz freigegeben („Getrennt“).

### Firewall und Internet

- Das Spiel nutzt **UDP** auf dem eingestellten Port (Standard 7777).
- LAN: meist keine weitere Konfiguration; ggf. UDP-Port in der Firewall des Hosts freigeben (Windows Defender Firewall bzw. `ufw`/`firewalld` unter Linux).
- Internet: Der Host muss den UDP-Port am Router an seinen Rechner weiterleiten (Port Forwarding) oder ein LAN-VPN (z. B. Tailscale, ZeroTier, WireGuard) verwenden. Es gibt bewusst **kein** Relay, kein NAT-Traversal und keine Raumcode-Cloud.
- Die Lobby ist nur ein einfacher Passwortschutz; die ENet-Verbindung ist nicht verschlüsselt. Nicht für sensible Netzwerke gedacht.

---

## Spielmodi

Ausschließlich klassischer Standard-Blechfußball in vier Teamgrößen:

| Format | Spieler | Plätze pro Team |
|---|---|---|
| 1v1 | 2 | 1 |
| 2v2 | 4 | 2 |
| 3v3 | 6 | 3 |
| 4v4 | 8 | 4 |

### Online (nur über Host)
Wie oben beschrieben: Host-Listen-Server, direkter Beitritt, keine Bots im Online-Match, alle Plätze mit Menschen besetzt.

### Offline: Match gegen Bots
Im Hauptmenü unter **„Gegen Bots“**: Format 1v1–4v4 und Schwierigkeit **Leicht / Normal / Schwer** wählen. Du spielst in Blau (Slot 0), alle übrigen Plätze werden mit Bots besetzt (in 2v2–4v4 auch mit einem bzw. zwei Bot-Teamkollegen). Es gelten dieselben Regeln wie online (5 Minuten, Countdown, Verlängerung, Boost-Pads, Demolition). Nach dem Spiel: **Revanche** oder zurück ins Menü.

Bot-Verhalten: Der ballnächste Spieler eines Teams greift an (fährt den Ball von der torabgewandten Seite an, schießt Richtung gegnerisches Tor, boostet bei freier Bahn, springt bei hohen Bällen), die übrigen decken zwischen eigenem Tor und Ball. Schwierigkeit steuert Reaktionszeit, Zielgenauigkeit und Boost-Nutzung.

### Offline: Training
Im Hauptmenü unter **„Training“**:
- **Freies Training**: Arena mit Ball, Pads und Boost; nach einem Tor kehrt der Ball in die Mitte zurück.
- **Schusstraining**: Der Ball erscheint an wechselnden Positionen vor dem gegnerischen Tor. Tore und Fehlversuche werden gezählt (Serie + beste Serie).
- **Flankentraining**: Der Ball startet hoch in der Luft in Tornähe – für Sprung-/Flugübungen.

Tasten im Training: **R** = Ball zurücksetzen (Übung: neuer Ball), **T** = Fahrzeug zurücksetzen.

Nicht enthalten: Bots im Online-Match, Training mit mehreren Spielern, Sondermodi (Basketball/Eishockey/Rumble), Mutatoren, Turniere, Ranglisten, Matchmaking, Shop, Skins, Fahrzeugklassen, Kampagne.

---

## Steuerung

### Tastatur

| Taste | Funktion |
|---|---|
| W / S | Gas, Bremse, Rückwärtsfahren (in der Luft: Neigung/Pitch) |
| A / D | Lenken am Boden, Luftsteuerung |
| Leertaste | Sprung; in der Luft Doppelsprung; mit W/A/S/D gerichteter Flip (Dodge) |
| Shift | Boost |
| Strg | Powerslide |
| Q / E | Air Roll (Rollen um die Längsachse in der Luft, wirkt auf die Flugbahn) |
| C | Ballkamera ein/aus |
| Tab | Spielerliste und Statistiken (gedrückt halten) |
| Esc | Spielmenü (Weiter / Verlassen) |
| R / T | Nur Training: Ball zurücksetzen / Fahrzeug zurücksetzen |

### Gamepad (Xbox-kompatibel)

Beim Start wird der angeschlossene Controller im Hauptmenü angezeigt (z. B. „Xbox-Gaminggerät“). Die Steuerung nutzt die Godot-Gamepad-Aktionen und zusätzlich einen direkten Rohdaten-Fallback (Achsen 4/5 für LT/RT, linker Stick, A/B/X/Y, LB/RB), falls ein Controller nicht über die Aktionen gemeldet wird.

| Eingabe | Funktion |
|---|---|
| Linker Stick | Lenken |
| RT / LT | Gas / Bremse |
| A | Sprung / Doppelsprung / Flip |
| B | Boost |
| X | Powerslide |
| Y | Ballkamera |
| LB / RB | Air Roll |
| Back | Spielerliste und Statistiken |
| Start | Spielmenü |

Menüs sind mit Maus, Tastatur und Gamepad bedienbar: D-Pad bzw. linker Stick navigieren den Fokus, **A** bestätigt, **B** schließt Overlays/Pause. Im Hauptmenü liegt der Fokus auf „Spiel hosten“, in der Lobby auf „Match starten“ (Host) bzw. „Bereit“ (Client), im Ergebnis auf „Revanche“.

---

## Architektur

```
blechfussball/
  project.godot, export_presets.cfg
  src/
    main.tscn, main.gd      # Ablaufsteuerung: Menü → Lobby/Offline → Spiel → Ergebnis
    config.gd               # alle zentralen Werte (Arena, Auto, Ball, Boost, Match, Netz)
    sim/
      car_sim.gd            # Arcade-Fahrphysik (auch für Client-Vorhersage)
      ball_sim.gd           # Ballphysik inkl. Tore/Netz
      boost_pads.gd         # 6 große + 28 kleine Pads, symmetrisch
      game_sim.gd           # autoritative Matchsimulation (Host/Offline)
      bot_ai.gd             # Bot-Steuerung für Offline-Matches
      training_sim.gd       # lokale Trainingsmodi (frei, Schuss, Flanke)
    net/
      lobby.gd              # Lobbyregeln (reine Logik, testbar)
      net.gd                # ENet Listen-Server/Client, RPCs, Snapshots, Reconnect
    game/
      world.gd              # 3D-Arena, Fahrzeuge, Ball, Pads, Kamera, Audio
    ui/
      ui_theme.gd           # gemeinsames Design (Blau/Orange, Panels, Hintergrund)
      menu_ui.gd, lobby_ui.gd, hud.gd
  tests/                    # Headless-Tests (Logik, Smoke, Netzwerk, End-to-End)
  tools/run_tests.ps1       # führt alle Testgruppen aus
  docs/research.md          # Recherche zur lokalen Rocket-League-Installation
```

Netzwerkprinzip:
- **Host autoritativ**: Simulation mit 60 Hz (`GameSim`), Eingaben der Clients werden bereinigt und auf Slots abgebildet.
- **Snapshots** mit 30 Hz über `unreliable_ordered` (Fahrzeuge, Ball, Pads, Zustand, Uhr, Stand, Statistiken, Ereignisse).
- **Client → Host**: Eingaben mit `unreliable_ordered`; Lobby/Matchsteuerung `reliable`.
- **Client-Vorhersage** für das eigene Fahrzeug mit demselben `CarSim`; Abgleich mit Host-Snapshots (harte Korrektur bei > 3 m oder > 30 Boost Abweichung, sonst weiche Korrektur).
- **Darstellung** fremder Fahrzeuge und des Balls: Glättung plus kurze Extrapolation (60 ms) der Ballgeschwindigkeit.
- **Ping**: Heartbeat alle 1 s (Client → Host → Client).
- **Reconnect**: getrennte Slots werden 30 s reserviert; Beitritt mit gleichem Namen stellt den Slot wieder her. Kein Host-Migration.
- **Validierung**: Protokollversion, Namensbereinigung (max. 20 Zeichen), Portbereich, Eingabewerte auf −1…1 begrenzt, unbekannte Slots ignoriert, veraltete Eingaben verfallen nach 20 Ticks.

Alle Werte stehen in `src/config.gd` (Meter, Sekunden, rad/s). Es sind eigene Designwerte, keine aus Rocket League extrahierten Daten.

---

## Tests

Alle Tests laufen ohne Fenster (headless). Ein Aufruf genügt:

```powershell
.\tools\run_tests.ps1 -Godot "C:\Pfad\zu\Godot_v4.8-stable_win64_console.exe"
```

Oder einzeln:

```powershell
# 1) Logik-Tests (Fahrzeug, Ball, Boost, Tore, Zeit, Verlängerung, Lobby, Snapshot, Eingabevalidierung)
godot --headless --path blechfussball --script res://tests/run_tests.gd

# 2) Smoke-Test: 3D-Welt, HUD, Lobby-UI aufbauen und aktualisieren
godot --headless --path blechfussball res://tests/smoke_ui_world.tscn

# 3) Netzwerk-Harness: Host- und Client-Prozess über ENet (Port 17777)
godot --headless --path blechfussball res://tests/net_harness.tscn -- host 17777 4
godot --headless --path blechfussball res://tests/net_harness.tscn -- client 17777 4

# 4) End-to-End: echte Main-Szene, Lobby, Match, Tor, Ergebnis, Lobby, Revanche (Port 17788)
godot --headless --path blechfussball res://tests/main_flow.tscn -- host 17788
godot --headless --path blechfussball res://tests/main_flow.tscn -- client 17788

# 5) Lokale Offline-Modi über die echte Main-Szene (Training + Match gegen Bots)
godot --headless --path blechfussball res://tests/local_modes.tscn
```

Zuletzt tatsächlich ausgeführt (Windows, Godot 4.8.stable.official.6b1d9928d):

- Logik-Tests: **174 bestanden, 0 fehlgeschlagen** (inkl. Bot-KI und Training)
- Smoke-Test: **SMOKE_OK world/hud/lobby/menu**
- Netzwerk-Harness: Client `snapshots=120, inputs=241, ping=7 ms, slot=1`; Host `Client-Auto 7.75 m bewegt, Ball 1.10 m, Zustand=playing`
- End-to-End: Host `Tor, Ergebnis, Lobby, Revanche – Zustand=playing`; Client `Tor gesehen=true, Auto bewegt=true, Ergebnis=true, Revanche-Zustand=countdown`
- Lokale Offline-Modi: `LOCAL_OK Training und Bots-Match laufen (Bot x 18.00 -> -11.75, Zustand playing)`

Hinweis: Die Testskripte beenden Godot mitten im Frame; dabei meldet Godot beim Beenden „ObjectDB instances were leaked“. Das betrifft nur den Testprozess, nicht das Spiel.

Nicht automatisiert geprüft: Sichtprüfung im Fenster, echte 8-Spieler-Runde über mehrere Rechner, Gamepad-Eingaben (nur Erkennung des angeschlossenen Controllers geprüft), Audioausgabe, Linux-Laufzeit.

---

## Paketierung (Windows und Linux)

Die Presets `Windows Desktop` und `Linux` stehen in `export_presets.cfg` und werden von Godot erkannt. Für einen Export müssen die **Export-Templates für 4.8** installiert sein (Editor: *Editor → Export-Templates verwalten*, oder das passende TPZ von godotengine.org nach `%APPDATA%\Godot\export_templates\4.8.stable` bzw. `~/.local/share/godot/export_templates/4.8.stable` entpacken).

```powershell
godot --headless --path blechfussball --export-release "Windows Desktop" build/windows/Blechfussball.exe
godot --headless --path blechfussball --export-release "Linux" build/linux/Blechfussball.x86_64
```

Tatsächlich geprüft wurde nur die Preset-Erkennung: Beide Aufrufe scheiterten mit „Keine Exportvorlage … gefunden“ – es wurde **kein** Paket erzeugt oder getestet. Der Projektcode ist reines GDScript ohne betriebssystemspezifische Aufrufe; ENet ist auf beiden Plattformen Teil von Godot. Für Linux genügt derselbe Projektordner (Godot 4.8 unter Linux öffnen oder Export-Templates nutzen).

---

## Bewusste Grenzen dieses Stands

- **Boost** wird nur beim aktiven Drücken verbraucht; Pads werden nur aufgenommen, wenn der Boost nicht bereits voll ist.
- **Demolition**: nur Überschall-Fahrzeug gegen Gegner bei ausreichendem Aufprall; kein Freundschaftstreffer.
- **Bots** gibt es nur offline (Match gegen Bots), nicht im Online-Match; sie spielen in den Stufen Leicht, Normal und Schwer mit Angriffs-/Deckungsverhalten, Boost, Sprung und Doppelsprung.
- **Training** ist offline und für einen Spieler; es gibt keine Fortschritts-Speicherung über die Sitzung hinaus.
- **Kein** Instant-Replay, kein Chat, keine Matchhistorie, keine Statistiken über Tore/Schüsse/Eigentore hinaus (Paraden werden nicht erfasst), kein Zuschauermodus.
- **Kein** Host-Wechsel; Host-Ausfall beendet das Match.
- **Ein** Standardstadion, **ein** Fahrzeugmodell (nur Teamfarbe), identische Fahrwerte für alle.
- Sounds werden zur Laufzeit als einfache Sinustöne erzeugt (keine Musik, keine Sprachausgabe).
- Passwort ist reiner Lobby-Schutz ohne Verschlüsselung.

---

## Herkunft der Werte (Recherche)

Die lokale Installation `D:\SteamLibrary\steamapps\common\rocketleague` wurde nur lesend untersucht:

- **REA**: `open_binary` identifizierte `Binaries\Win64\RocketLeague.exe` als PE/x86_64 (SHA-256 `5705f7d9…7bbf`). Die Ghidra-Analyse über die MCP-Sitzung scheiterte an Zeitlimit bzw. am 2-GB-Standardheap; über die REA-CLI mit 16 GB Heap lief sie erfolgreich durch (90.546 Prozeduren, 63.164 Strings). Eine gezielte Stringsuche fand 646 Treffer mit UnrealScript-Klassen- und Funktionsnamen (u. a. `GameEvent_Soccar_TA`, `ACarComponent_Boost_TA`, `ABall_TA`, `RespawnDelay`, `GetOvertime`, `EventDemolishedCar`) – aber keine Zahlenwerte.
- **developer (lokale KI)**: las die vier `.ini`-Dateien (u. a. Standardtastenbelegung, Gamepad-Zuordnung, Doppeltipp-Zeit 0,25 s, Gamepad-Deadzone 0,3, Stats-API-Ports, RLBot-Port) und suchte in den `.upk`-Paketen nach Klartextwerten. Die Soccar-Standardwerte (Boost, Pads, Ballradius, Arenamaße, Zeiten) waren **nicht** im Klartext auffindbar.

Details: `docs/research.md`. Alle Spielwerte in `src/config.gd` sind eigene Festlegungen.

---

## Lizenz / Assets

Der gesamte Code und die prozedural erzeugten Inhalte gehören zum Projekt. Es werden keine Dateien aus Rocket League mitgeliefert oder geladen.
