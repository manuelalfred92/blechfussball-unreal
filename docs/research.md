# Recherche: Lokale Rocket-League-Installation

Ziel: Für den eigenständigen Nachbau (Godot, „Blechfussball“) prüfen, welche Werte sich aus der lokalen Installation `D:\SteamLibrary\steamapps\common\rocketleague` belegen lassen. Es wurden keine Dateien verändert, nichts ausgeführt und keine Assets übernommen.

## 1. REA-Analyse der ausführbaren Datei

- `tools.rea.open_binary` auf `D:\SteamLibrary\steamapps\common\rocketleague\Binaries\Win64\RocketLeague.exe`
  - Ergebnis: `kind: executable`, `format: pe`, `architecture: x86_64`
  - SHA-256: `5705f7d9b7fff520b880b8723321a5115b57d9e981333e7a68024328a8bf7bbf`
  - Dateigröße: 40.051.200 Bytes (Version 19.12.2026)
- Erste Ghidra-Versuche über die REA-MCP-Sitzung:
  - Standardlimit 330 s: `provider_timeout`.
  - Nach `update_analysis_settings` (`ghidra.startup_timeout_ms` = 900000): `execution_failure`; Diagnose `Can't checkpoint with locked buffers (1 locks found)`.
  - Erneuter Versuch in der MCP-Sitzung: `java.lang.OutOfMemoryError: Java heap space`; Ghidra lief mit dem Standard-Heap `-Xmx2G`.
- **Erfolgreicher Lauf über die REA-CLI** (gleiche REA-Version 7.2.0, Ghidra 12.2) mit `GHIDRA_HEADLESS_MAXMEM=16G` und `REA_GHIDRA_STARTUP_TIMEOUT_MS=900000`:
  - Laufzeit 680,7 s, Exit 0, Evidence-ID `ev_8b161c8d9dfa400e9e066c3f7e901340054c1c27d50cac742568686e9fd78c27`
  - Image-Basis `0x140000000`
  - 9 Segmente: `Headers` (1.024 B), `.text` (27.803.648 B, `0x140001000`–`0x141a85000`), `.rdata` (8.839.168 B), `.data` (2.854.912 B), `.pdata` (1.396.736 B), `_RDATA` (81.920 B), `.rsrc` (126.976 B), `.reloc` (724.992 B), `tdb` (6.224 B)
  - **90.546 Prozeduren**, **63.164 Strings** (Ghidra-Inventar; `discovery_coverage: unknown`)
  - Verweise auf PDB `TAGame-Win64-Shipping.pdb` (GUID `8ae17eec-5d58-44fe-b343-2964e1125a5c`), Ladezustand unbekannt – keine Symbolnamen geladen
  - Einschränkung des Providers: gezählt werden nur Ghidra-definierte Strings/Funktionen; gepackte/undefinierte Bytes können fehlen.

**Fazit REA:** Die Binärdatei ist statisch analysierbar (Import/Autoanalyse erfolgreich mit ausreichendem Heap). Ohne geladene PDB sind Funktionsnamen generisch; verwertbare Spielmechanik-Erkenntnisse liefert die gezielte Stringsuche (Abschnitt 1.1).

Hinweis: Die REA-MCP-Sitzung startet Ghidra mit Standard-Heap (2G). Für erfolgreiche Analysen in der MCP-Sitzung muss `GHIDRA_HEADLESS_MAXMEM=16G` in der Startumgebung des REA-MCP-Servers gesetzt und der Server neu gestartet werden (z. B. `environment`-Eintrag beim `rea`-MCP-Server in der OpenCode-Konfiguration).

### 1.1 Ghidra-Stringsuche über die REA-CLI

- Aufruf: `rea search <RocketLeague.exe> --mode regex --pattern 'soccar|kickoff|boost|demolition|demolish|overtime|mutator|respawn|ball_ta|car_ta|gameevent' --json` mit `GHIDRA_HEADLESS_MAXMEM=16G`
- Laufzeit 687,4 s, Exit 0, Evidence-ID `ev_de4b1764ac9e0b9b097ed11763e0973b2e0d8e4f7cf701aea9a4747c36c1b624`
- **646 Treffer** (593 UTF-16, 53 US-ASCII), davon 626 verschiedene Zeichenketten; vollständige Trefferliste in der CLI-Ausgabe (`rl_search.json`, nicht im Repository)
- Verteilung nach Stichwort (Treffer, nicht verschieden): `boost` 528, `gameevent` 38, `car_ta` 24, `soccar` 23, `ball_ta` 20, `mutator` 14, `demolish` 11, `overtime` 4, `respawn` 4, `demolition` 2, `kickoff` 0
- Die Treffer sind UnrealScript-Klassen-, Funktions- und Feldnamen des Spiels (keine Zahlenwerte), z. B.:
  - `TAGame.GameEvent_Soccar_TA` (`0x141ed6e78`), `GameEvent_Soccar_TA`, `GameEvent_SoccarPrivate_TA`, `GameEvent_SoccarSplitscreen_TA`, `Archetypes.GameEvent.GameEvent_SoccarLan`, `SoccarPong`
  - `ABall_TA` (`0x141ed8b90`) mit `execPredictGroundPosition`, `execPredictPosition`, `execOverrideBallTexture`
  - `ACarComponent_Boost_TA` (`0x141ec4cd0`) mit `execApplyForces`, `execCanActivate`, `execCanDeactivate`, `execIsBoostRestricted`, `execPrePhysicsStep`, `execSetBoostAmount`; `ACarComponent_Boost_KO_TA`, `SetReplicatedBoostAmount`, `EventBoostAmountChanged` (`0x141ece328`), Feld `TAGame.CarComponent_Boost_TA:bUnlimitedBoost`
  - `AVehiclePickup_Boost_TA`, `ACarComponent_FlipCar_TA` (`execApplyForces`, `execPrePhysicsStep`)
  - `RespawnDelay` (`0x141ecb338`), `RespawnDelayScale`, `GetOvertime` (`0x141ed04a0`), `EventDemolishedCar` (`0x141ece8a8`), `EventReplicatedDemolish`, `EventDemolitionSave`, `DemoFXMutator`, `ACarComponent_TerritoryDemolish_TA`
  - `APylon_Soccar_TAexecClampToField` (`0x141ec5880`), `Mutators_Balls`, `UMutatorGameSetting_TA`, `Mutator=`
- Diese Namen belegen die Existenz von Spielklassen und Funktionen (z. B. Boost-Komponente, Fahrzeug-Flip, Respawn-Verzögerung, Verlängerung, Demolition-Ereignisse). Sie belegen **keine** konkreten Zahlenwerte oder Formeln; dafür wären Dekompilation und Konstantenanalyse einzelner Funktionen nötig.

## 2. Recherche durch die lokale KI (Subagent `developer`, Muse-Glimmer)

Der Subagent las ausschließlich und berichtete:

### 2.1 `TAGame\Config\DefaultInput.ini` (532 Zeilen)

- Basis: `[ProjectX.ControlPreset_X]`, `BasedOn=..\Engine\Config\BaseInput.ini`
- PC – Fahren/Luftkontrolle: `ThrottleForward=W`, `ThrottleReverse=S`, `SteerRight=D`, `SteerLeft=A`, `PitchUp=S`, `PitchDown=W`, `YawRight=D`, `YawLeft=A`, `RollRight=E`, `RollLeft=Q`
- PC – Aktionen: `Boost=LeftShift`, `Jump=Spacebar`, `JumpAlternative=LeftMouseButton`, `Handbrake=RightMouseButton`, `SecondaryCamera=MiddleMouseButton`, `RearCamera=LeftControl`, `FreeLookRecenter=V`, `ToggleScoreboard=Tab`, `ToggleMidGameMenu=Escape`
- Presets `Standard`/`Legacy`: u. a. `Boost=LeftMouseButton`, `Jump=RightMouseButton`, `Handbrake=LeftShift`, `SecondaryCamera=Spacebar`
- Gamepad: Gas = rechter Trigger, Bremse = linker Trigger, Lenken = linker Stick, `Jump=A`, `Boost=B`, `Handbrake=X`, `SecondaryCamera=Y`, `ToggleScoreboard=LeftShoulder`, `ToggleMidGameMenu=Start`
- Eingabeparameter: `TapTime=0.5`, `DoubleTapTime=0.25`, `GamepadDeadzone=0.3`
- Nicht gefunden: Kamera-FOV/Distanz/Höhe/Pitch, BallCam-Parameter, Physikwerte, Host-/Server-Einstellungen

### 2.2 `TAGame\Config\DefaultSystemSettings.ini`

- Rendering/Auflösung: `Fullscreen=False`, `ResX=1280`, `ResY=720`, `UncappedFramerate=False`
- Textur- und Detailprofile (MaxLODSize 128–4096, DetailMode 0–2)
- Nicht gefunden: Physik, Netzwerk, Boost/Ball/Arena-Werte

### 2.3 `TAGame\Config\DefaultStatsAPI.ini`

- `Port=49123` (TCP), `WebPort=49124`, `PacketSendRate=0`

### 2.4 `TAGame\Config\DefaultRLBot.ini`

- `ControllerURL="127.0.0.1:50000"`, `PacketSendRate=60`

### 2.5 `TAGame\CookedPCConsole\`

- Bestand: 21.543 Dateien, davon 18.730 `.upk`, 1.356 `.bnk`, 843 `.ewem`, 392 `.wem`, 185 `.tfc`, 24 `.ebnk`, 13 `.bin`; keine `.ini/.txt/.json/.xml`
- Geprüfte Kandidaten (kurze String-Suche, keine Dekompilierung):
  - `GameInfo_Soccar_SF.upk` (1.642.161 Bytes)
  - `ARC_Standard_Field.upk` (10.846.555 Bytes), `ARC_Standard_P.upk` (34.243.633 Bytes), `CS_Field.upk` (3.832.881 Bytes)
  - `Coalesced_INT.bin` (1.830.816 Bytes)
- Ergebnis: keine Klartext-Treffer für `Boost`, `BallRadius`, `Pickup`, `Kickoff`, `Countdown`, `Soccar`, `Arena`, `Field`, `Radius`, `Spawn`, `Timer`, `Duration`

### 2.6 Nicht gefundene Standardwerte

| Wert | Befund |
|---|---|
| Boost-Startwert | nicht gefunden |
| Boost-Pads (Menge, klein/groß, Respawn) | nicht gefunden |
| Spieldauer / Countdown | nicht gefunden |
| Ballradius | nicht gefunden |
| Arenamaße / Anstoßpositionen | nicht gefunden |
| 1v1–4v4, Host-Mechanik, Ports | nicht gefunden |

Die Werte liegen vermutlich komprimiert in den `.upk`-Dateien und wären ohne Unreal-Engine-3-Dekodierung nicht lesbar.

## 3. Konsequenz für das Spiel

Alle Werte in `src/config.gd` sind **eigene Designwerte** (Meter/Sekunden), die an das Genre angelehnt sind, aber nicht als aus dem Original extrahiert ausgegeben werden. Die Tastenbelegung folgt den üblichen Genre-Konventionen (WASD, Leertaste, Shift, Strg, Q/E, C, Tab, Esc) und wurde für das eigene Spiel eigenständig festgelegt.
