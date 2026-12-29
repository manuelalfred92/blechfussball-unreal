# P10 – Physik-Integrationsreview Blechfussball/RocketSim

Stand: 25.12.2026. Umsetzungsstand: P10a–c und P10f umgesetzt und vom Tester bestätigt (25.12.2026); zusätzlich P10c-Nachbesserung (Cadence-Akkumulation) und P10e-Teil (Gamepad-Achsen direkt, Deadzone 0,25, Tastatur-Vorrang) sowie Kamera-Orbitzentrum auf Hitbox-Mitte (P9-Feedback) umgesetzt – 65/65 Tests, 31 Messwerte unverändert. Offen: P10d, P10e-Rest, P10g–j. P10f belegt die Äquivalenz Adapter = direkter BFRS-Lauf (Freiflug, zentraler/außermittiger Auto-Ball-Kontakt, Masse 30) und klärt die Rückprallmetrik: Höhenverhältnis 0,343 (≈ 0,36), Normalgeschwindigkeitsverhältnis 0,600 (= RL-Restitution 0,6). Nutzerentscheidung 25.12.2026: Ball-Restitution bleibt bei RL 0,6. Quelle: Architect-Review auf Grundlage geprüfter Code-Auszüge. Als „zu prüfen“ oder Hypothese markierte Punkte sind vor einer Umsetzung am Quelltext bzw. per Test zu belegen. Diese Datei ist die Umsetzungs-Spec für P10a–P10j; **zuerst umzusetzen sind P10a, P10b, P10c**.

**Aktualisierung 29.12.2026 (Leitung, P10-Rest):** P10g ist im Code erfüllt (`BallVisualScale = 1,0`, Ruheabstand 1,90 uu; die Option 0,92 ist überholt). „Protokollversion 3 bleibt“ gilt nur für die damaligen P10-Pakete; aktuell ist Protokollversion 5 (P13). P10i bezieht sich auf das P14-Mesh (45-Grad-Ecken mit Übergängen Radius 900, Tor 892,755 × 642,775, Deckenrampe 512). Umgesetzt und geprüft (Nachweis in `plan/PHYSIK.md`, Abschnitt P10): `RocketSim.ArenaContacts` (P10i), `RocketSim.StepRateReference` (P10d, Messung), `Adapter.ControlSemantics` + `Adapter.PowerslideReference` (P10e-Rest), `RocketSim.SpinReference` (P10h), Netzmessung `NetInputStats`/`NetMatch Ende` mit `nettest.ps1`-Prüfungen (P10j). P10 (a–j) abgeschlossen; offen nur echtes LAN/WAN und Client-Interpolationsalter.

## Architekturentscheidung in Kürze

Die einfachste tragfähige Zielarchitektur bleibt:

```text
PlayerController
  └─ Eingaben pro Frame abtasten, mit 60 Hz an GameMode/Host übergeben
       └─ FBFSim mit festem 60-Hz-Regelschritt
            └─ RocketSim-Adapter mit zwei 120-Hz-RS-Ticks je Regelschritt
                 └─ autoritativer Zustand → Replikation → Darstellung
```

Grenzen:

- Der Host wählt das Backend zentral; Clients senden weiterhin nur Eingaben.
- `FBFSim`, Spielregeln, Countdown, Bots und Netz-Snapshots bleiben zunächst bei 60 Hz. RocketSim läuft bereits mit 120 Hz.
- RPC-Signatur bleibt unverändert; `ProtocolVersion = 3` bleibt.
- Effektive RocketSim-Werte werden aus RocketSim gelesen, nicht erneut als Unreal-Sollkonstanten gepflegt.
- Darstellungsfehler und Physikfehler getrennt untersuchen.
- Keine Client-Prädiktion, keine neue Arena-Geometrie und keine Umstellung des gesamten Spiels auf 120 Hz ohne vorherigen Messbefund.
- Legacy wird nur noch explizit mit `-physics=legacy` gestartet; seine 31 Messwerte bleiben wertgleich.

## 1. Kurzfazit

| Priorität | Integrationspunkt | Einordnung | Bewertung |
|---|---|---|---|
| 1 | **Ohne Schalter läuft weiterhin Legacy.** | Im Code belegt | „RocketSim ist Standard“ ist derzeit nicht erfüllt. |
| 2 | **Eingaben werden nur mit 20 Hz abgetastet und gesendet.** | Im Code belegt | Deutlichste belegte Ursache für träges Fahren: bis zu 50 ms Sample-Alter, verlorene kurze Eingaben, grobe Sprung-Halteauflösung. |
| 3 | **`BallMassScale = 1.5` erzeugt standardmäßig 45 statt 30 Ballmasse.** | Im Code belegt | Direkte Abweichung von `RLConst::BALL_MASS_BT = 30`, besonders für Auto-Ball-Kontakte relevant. |
| 4 | **Sichtbare Kugel schwebt im Ruhezustand rechnerisch 9,20 uu über dem Boden.** | Geometrie belegt; Symptomursache Hypothese | `91.25 × 0.92 = 83.95`; sichtbarer Unterrand `93.15 − 83.95 = 9.20`. Physikalischer Unterrand: `1.90` uu. |
| 5 | **60-Hz-`FBFSim` mit zwei 120-Hz-RS-Ticks ist nicht automatisch ein Fehler.** | Im Code belegt; Restabweichung zu prüfen | Physikfrequenz entspricht bereits 120 Hz; Unterschied ist die Eingabeauflösung (gleiche Controls für zwei RS-Ticks). Erst nach P10c messen. |
| 6 | **Arena-Rampen, Ball-Spin und Drag sind noch nicht ausreichend als RL-fidelity belegt.** | Hypothese/offen | Acht Segmente/Radius 256 erzeugen Facetten; Wand-Decke-Rampe ungeprüft. `noBallRot=false` gesetzt, aber Rotationsreibung/Drag-Anwendung im RS-Quelltext verifizieren. |

Die Adapterwerte für Pitch, Steer, Yaw und Roll sprechen eher **gegen** einen einfachen Vorzeichenfehler. Die gemeinsame Belegung von Steer/Yaw bzw. Throttle/Pitch ist kontextabhängig sinnvoll. Auffällig ist die Gamepad-Air-Roll-Belegung.

## 2. Bewertung je Symptomkategorie

### 2.1 Ball – Flugkurve

- Im RocketSim-Zweig gelten RS-Mutatorwerte, nicht `BFConfig::BallAirDrag = 0.0305`. RS-Vorgabe `ballDrag = 0.03`; `BFConfig::BallAirDrag` ist hier ungenutzt.
- `BallMassScale = 1.5` ändert freien Flug ohne vorherigen Kontakt nicht über die Gravitation; nach einem Autotreffer ändert sich aber der Startzustand.
- `SetBallState` setzt bei exakt null Geschwindigkeit `vel.z -= 1`; ein gesetzter ruhender Ball startet nicht mit exakt null Vertikalgeschwindigkeit.

Prüfschritte:

1. Effektive Mutatorkonfiguration nach Init auslesen: `gravity.z`, `ballMass`, `ballDrag`, `ballRadius`, `ballMaxSpeed`, `ballWorldFriction`, `ballWorldRestitution`.
2. Freien Ball mit definiertem Anfangszustand direkt über `BFRS` und über `FBFPhysicsRocketSim` simulieren; pro RS-Tick Position/Geschwindigkeit, Vorzeichenwechsel `vel.z`, Apex, Wurfweite vergleichen.
3. Denselben Flug nach reproduzierbarem Autotreffer separat messen.
4. Rückprallwert `0.343` nicht mit `BALL_RESTITUTION = 0.6` gleichsetzen; Metrik zuerst klären (Normalgeschwindigkeitsverhältnis vs. Höhen-/Energieverhältnis).
5. Im RS-Quelltext `BALL_DRAG`/`ballDrag` und Ball-Integration prüfen.

### 2.2 Ball – Auto-Ball-Kontakt

- Wahrscheinlichste Ursache: 45 statt 30 Ballmasse; zusätzlich kann die Sichtskalierung einen korrekten Treffer optisch falsch erscheinen lassen (Hypothese mit Hitbox-/Debug-Overlays prüfen).
- `BallHit`-Episoden (Vier-Schritt-Fenster, Peak `|Δv| > 100 uu/s`) steuern Ereignis-/Feedback-Erkennung, nicht den RS-Kontakt.
- `HandleEvents` rechnet `Strength` bereits mit Ballmasse 30; nach Rückkehr zu Default 1.0 passt das.

Prüfschritte: zentrale und außermittige Kollisionen direkt gegen denselben RS-Arena-Zustand; vor/nach Kontakt Auto-/Ballgeschwindigkeit, `ExtraVel`, Ball-`AngVel`, Kontaktposition, Anzahl BallHit-Episoden messen; weichen und harten Kontakt aus dem `HitVolumeThreshold`-Szenario mit Masse 30 (und optional 45) wiederholen. Keine lineare Umrechnung um 1,5 oder 2/3.

### 2.3 Ball – Wand-/Tor-Reaktion

- Ebenen Seitenwände, Boden, Decke: RocketSim. Endwände, Ecken, Rampen, Tore: BF-Mesh.
- Boden-Wand-Rampe: Viertelkreis-Näherung, 8 Segmente, Radius 256; RL-Form nicht kreisförmig (P3-Notiz). Wand-Decke-Rampe ebenfalls 8 Segmente/Radius 256, ungeprüft.
- Endwand-/Torraumtests belegen Kollision und Toröffnung, nicht RL-Form von Ecken/Rampen/Torrahmen.

Prüfmatrix: ebene Seitenwand/Endwand, Boden, Decke, Ecke längs/quer, Boden-Wand-Rampe (mehrere Höhen), Wand-Decke-Rampe, Pfosten, Querlatte, Torseiten, Torrückwand; je Fall Auftreffpunkt, Normal-/Tangentialgeschwindigkeit, `AngVel`, Durchdringung/Tunneling, Goal-Callback; zusätzlich bei `BALL_MAX_SPEED = 6000`. Adapter gegen direkten `BFRS`-Lauf mit demselben BF-Mesh vergleichen. Im RS-Quelltext `ballWorldFriction`, `ballWorldRestitution`, `ARENA_COLLISION_BASE_FRICTION`, `ARENA_COLLISION_BASE_RESTITUTION` prüfen. **Keine sofortige Erhöhung der Segmentzahl.**

### 2.4 Ball – Ruhen/Absprunghöhe

- Physikalische Ruhehöhe `93.15`, Radius `91.25`, Abstand `1.90` uu. Sichtbar bei Skalierung 0,92: Radius `83.95`, Abstand `9.20` uu.
- Kickoff/Training setzt `93.25` = `0.10` uu über `BALL_REST_Z`.
- Wake-Kunstgriff `−1 uu/s` nicht entfernen, solange der Ball sonst schläft; nur ersetzen, wenn eine echte RS-/Bullet-Aktivierung nachgewiesen denselben Test erfüllt.

Prüfschritte: Kickoff/Training/`DebugSetBall` bis Ruhe simulieren (Pos.Z, Vel, Schlafzustand, sichtbarer Unterrand); Kickoff nach vorherigem Drall (Rot/AngVel definiert zurückgesetzt); mit `BallVisualScale = 0.92` und testweise `1.0` dasselbe G0-Szenario; Ballaktivierung im Bullet-Zugriff prüfen.

### 2.5 Ball – Spin/Rotation

- `noBallRot=false` explizit gesetzt; Zustände aus RS gelesen; `BALL_MAX_ANG_SPEED = 6`.
- Sichtbare Orientierung im RocketSim-Zweig: exponentieller Slerp mit Faktor 16 (verändert die Physik nicht).

Prüfschritte: Quaternion-Roundtrips um alle drei Achsen, `q`/`−q`; RS-`AngVel` gegen BF-`AngVel` je Einzelachse mit Vorzeichen; Rolltest ohne Schlupf (`+X` → `AngVel +Y`, `+Y` → `AngVel −X`); Schuss mit Drall + Wand-/Bodenkontakt; `|AngVel|` nach Schritt gegen Cap 6; im RS-Quelltext `noBallRot`, `BALL_MAX_ANG_SPEED`, Ball-Rotationsintegration und Einfluss auf Reibung/Restitution prüfen.

### 2.6 Auto-Fahrt

Belegte Hauptursachen:

1. Ohne Flag lief bisher Legacy.
2. 20-Hz-Polling/Senden erzeugt Totzeit und verliert kurze Eingaben.
3. Jump-Halten nur in 50-ms-Stufen; `JUMP_MAX_TIME = 0.2 s` umfasst damit etwa vier Intervalle statt zwölf bei 60 Hz.
4. Online kommen Host-/Netzlaufzeit und Darstellungsinterpolation hinzu; keine Client-Prädiktion.

Adapterbewertung: Pitch-Spiegelung durch gemessenen RS-Rohwert begründet und beizubehalten; Steer/Yaw/Roll haben Vorzeichennachweise; Steer+Yaw auf LeftX bzw. Throttle+Pitch auf W/S ist kontextabhängig sinnvoll; `Drift → handbrake` entspricht dem RS-Interface (bool); auffällig ist `Gamepad_RightX` gleichzeitig auf `MoveRoll` und `AirRoll`, während `FaceButton_Left` nur Drift auslöst (Standardbelegung mit Nutzergerät klären).

Prüfschritte: Kette physische Eingabe → `PollInput` → RPC/`SetLocalInput` → `ClientInputs` → RS-Controls mit Sim-Tick aufzeichnen; Sprung kurz/mehrere Haltezeiten/0,2 s/länger; Lenkung/Powerslide am Boden, Pitch/Yaw/Roll in der Luft, Drift-Air-Roll am Gamepad; im RS-Quelltext `handbrake`, `POWERSLIDE_RISE_RATE`, `POWERSLIDE_FALL_RATE` prüfen.

## 3. Umsetzungs-Spec in Paketen

### P10a – RocketSim wirklich zum Standard machen

Ziel: Ohne Flag RocketSim; Legacy nur explizit `-physics=legacy`; kein Protokollbruch.

Betroffene Stellen: `BFPhysicsBackendFromCommandLine`/`BFPhysicsBackendFromValue` und zugehörige Implementierung (`Source/Blechfussball/BFPhysics.h/.cpp`), `ABFGameMode::BeginPlay` (nur prüfen), `tools\physiktest.ps1`, Start-/Testdokumentation, Test `Blechfussball.Adapter.BackendSwitch`.

Änderung:

| Eingabe | Neues Ergebnis |
|---|---|
| kein `physics=`-Token | RocketSim |
| `physics=rocketsim`, case-insensitiv | RocketSim |
| `physics=legacy` | Legacy |
| unbekannter Wert | RocketSim plus eindeutiger Warn-Log |

Die Legacy-Testgruppe erhält künftig ausdrücklich `-physics=legacy`. RocketSim-Smokes laufen mindestens einmal **ohne** Physikflag. `bUseRocketSim` wird weiterhin aus der Hostentscheidung repliziert; Bool und RPC bleiben; `ProtocolVersion = 3`.

Akzeptanzkriterien:

- `BackendSwitch` deckt fehlendes Flag, beide expliziten Backends, Groß-/Kleinschreibung und unbekannten Wert ab.
- Legacy-Testlauf erzeugt exakt dieselben 31 Messwerte.
- Standard-Smokes `-autotrain` und `--self-test` verwenden nachweislich RocketSim.
- Listen-Host ohne Flag repliziert `bUseRocketSim=true`; Host mit `-physics=legacy` repliziert `false`.
- `tools\nettest.ps1` bleibt PASS, Protokollversion bleibt 3.

### P10b – RL-Ballmasse und effektive RS-Konfiguration

Ziel: Standard-Ballmasse 30 entsprechend `RLConst::BALL_MASS_BT`; wirksame RS-Werte messbar machen.

Betroffene Stellen: `BFConfig.h` (`BallMassScale`), `Source/BFRocketSim/Private/BFRocketSim.cpp`, `Source/BFRocketSim/Public/BFRocketSim.h`, `Source/Blechfussball/BFPhysicsRocketSim.cpp`, `tools\physiktest.ps1`.

Änderung:

1. `BallMassScale` von `1.5f` auf `1.0f` (RL-Default); `-bf.BallMassScale=...` als Testknopf behalten.
2. Diagnose-Wrapper `BFRS::GetEffectiveMutatorConfig(Arena)` (Name/Form offen) auf Basis von `Arena::GetMutatorConfig()` (im Spike-Quelltext bestätigt) ergänzen; flache Diagnose-Sicht, keine neuen Sollkonstanten.
3. Nach `CreateArena` einmalig effektive Werte protokollieren: Gravity, Ballmasse/-radius/-drag/-maxspeed, Ball-Weltreibung/-restitution, `goalBaseThresholdY`; Car-Masse und Boost-/Sprungwerte als Diagnose, sofern über denselben Getter verfügbar.
4. `noBallRot=false` weiterhin explizit setzen.

Akzeptanzkriterien:

- Default: effektive Ballmasse entspricht `RLConst::BALL_MASS_BT` (30).
- Testknopf 1,5: effektive Masse entspricht `1.5 × RLConst::BALL_MASS_BT` (45).
- Effektive Gravity `−650`, Drag `0.03`, Radius `91.25`, Maxspeed `6000`, Goal-Schwelle `5124.25` (am Quelltext prüfen).
- Kein `SetMutatorConfig` nach `AddCar` in diesem Paket.
- Geänderte Kontaktmesswerte werden aus festem Replay neu gemessen und begründet, nicht proportional geschätzt.

### P10c – Eingabekette auf 60 Hz, ohne Protokolländerung

Ziel: Weniger Stale-Input, keine 50-ms-Sprungquantisierung, kurze Sprung-Edges zwischen Sends nicht verlieren.

Betroffene Stellen: `ABFPlayerController::Tick`, `SendInput`, `PollInput`, `ABFGameMode::SetLocalInput`, `SetClientInput`, bestehende RPC `Server_SendInput`, `tools\nettest.ps1`.

Änderung:

1. `PollInput()` in jedem Controller-Tick ausführen und den vollständigen aktuellen `FBFInput` zwischenspeichern.
2. Senden/lokale Übergabe mit Zielintervall `1/60 s` statt `0.05 s`.
3. Pro Controller-Tick höchstens einen Netz-Send mit dem neuesten Zustand; keine Burst-RPCs mit mehrfach demselben veralteten Zustand.
4. Interne Jump-Flankenverriegelung: steigende Jump-Flanke zwischen zwei Sends merken; beim nächsten Send mindestens einmal `Jump=true` übertragen; danach wieder dem aktuellen Haltezustand folgen.
5. Serverseitig weiterhin den letzten validen, geklemmten Zustand je festem Sim-Schritt verwenden.
6. RPC-Name und Parameterliste unverändert; keine Sequenz/Timestamps in diesem Paket.

Grenzen: Bei weniger als 60 gerenderten FPS bleibt die Abtastung frame-limitiert. Der Edge-Latch schützt vor Überspringen zwischen zwei Sends, nicht vor Netzwerkverlust. Eine spätere Sequenz/Timestamp-Erweiterung wäre Protokollversion 4 und ist nicht erforderlich.

Akzeptanzkriterien:

- Deterministicher 60-Hz-Controllertreiber erzeugt im Beharrungszustand 60 statt 20 Eingabeübergaben pro Sekunde.
- Ein zwischen zwei Sends einmal gedrückter und wieder losgelassener Jump erzeugt genau einen `Jump=true`-Sample, gefolgt vom Loslassen.
- Ein Input-Replay mit `0.2 s` Jump-Halten entspricht dem direkten RS-Replay mit identischem Control-Zeitplan (falls im Automationstest nicht vollständig abbildbar, Cadence/Latch testen und Lücke nennen).
- Steer/Throttle/Jump/Boost bleiben zwischen zwei Sim-Schritten nicht zusätzlich 50 ms alt.
- Netztest und `ProtocolVersion 3` bleiben PASS; Input-Paketaufkommen wegen Verdreifachung messen.

### P10d – Tick-Takt beibehalten und Restabweichung messen

**`BFConfig::TickRate = 60` vorerst nicht ändern** (Adapter führt je `1/60`-Schritt zwei RS-Ticks aus = 120 Hz Physik). Begründung: Verdopplung von `FBFSim` allein erzeugt keine frischeren Eingaben; Vollmigration auf 120 Hz berührt Countdown, GoalPause, Respawn, `Bot.Think(Dt)`, Trainingslogik, Snapshot-Erzeugung und Performance. Inputqueue nur im Adapter würde eine zweite Zeit-/Eingabeauflösung schaffen. Umsetzung: `Step60Hz` behalten; direkte RS-Referenz mit 60-Hz-Controlupdates (zwei RS-Ticks je Update) gegen 120-Hz-Controlaufzeichnung vergleichen (Springen mit mehreren Haltezeiten, Lenkung/Boost, Powerslide, Air-Roll). Erst bei relevanter reproduzierbarer Abweichung separates 120-Hz-Migrationspaket.

Akzeptanz: `Step60Hz` bleibt grün; dokumentiertes Replay zeigt die Differenz; keine Änderung an Countdown-/Bot-/Snapshot-Takt in P10.

### P10e – Control-Semantik und Belegung verifizieren

- `Pitch`: Adapter-Spiegelung `-Pitch` beibehalten; BF `Pitch +1 = Nase runter` durch End-to-End-Test belegen; keine zusätzliche Invertierung in `DefaultInput.ini`.
- `Steer`/`Yaw`: Vorzeichen beibehalten; gemeinsame LeftX-/D/A-Quelle zunächst beibehalten; Boden- und Luftkontext testen.
- `Throttle`/`Pitch`: W/S-Doppelbelegung zunächst beibehalten; am Boden darf Pitch keine Luftrotation erzeugen.
- `Drift`: bool auf `handbrake`; interne Powerslide-Rampe im RS-Quelltext verifizieren.
- `AirRoll`/`Roll`: Standardbelegung und Nutzergerät klären, bevor Gamepad-Belegung geändert wird.

Akzeptanz: Pitch +1 senkt Nase; Steer/Yaw/Roll-Messwerte bleiben im Toleranzrahmen; Boden-/Luftmatrix belegt; Powerslide Hold/Release entspricht direktem RS-Replay; Gamepad-Änderung getrennt abnehmen.

### P10f – Flug- und Auto-Ball-Referenztests

Festen Referenz-Replay-Testaufbau ergänzen, der denselben Arena-, Ball- und Autozustand direkt über `BFRS` und über den Adapter ausführt. Keine Änderung an `BALL_DRAG`, Restitution oder Extra-Impulsen, solange effektive Konfiguration und Referenzlauf übereinstimmen. BallHit-Erkennung nicht mit physikalischem Kontakt gleichsetzen; 100-uu/s-Schwelle und Vier-Schritt-Fenster zunächst unverändert. Rückpralltest eindeutig als Normalgeschwindigkeitsverhältnis oder Höhenmetrik definieren.

Akzeptanz: Freiflug und mindestens zwei reproduzierbare Auto-Ball-Kontakte stimmen mit direktem RS-Lauf überein; bei Abweichung Zustand/Zeitpunkt benennen; Kontakt und BallHit-/Lautstärke-Ereignis getrennt protokollieren; 31 Legacy-Werte unverändert.

### P10g – Ball-Sicht und Ruhezustand

Optionen:

| Option | Vorteil | Nachteil | Empfehlung |
|---|---|---|---|
| `BallVisualScale = 1.0`, kein Versatz | sichtbarer = physikalischer Radius; sichtbarer Ruheabstand `1.90` uu | ändert geschützte visuelle Skala und G0-Bilder; Nutzerabnahme nötig | **bevorzugt nach Freigabe** |
| 0,92 behalten, Mesh um `−7.30` uu versetzen | sichtbarer Unterrand = physikalisch `1.90` uu | Ballmittelpunkt 7,30 uu weg von Physik; Kontakte wirken evtl. falsch; ebenfalls sichtbar | nicht als Standard |
| 0,92 ohne Versatz | keine Änderung, geschützte Optik bleibt | sichtbarer Ruheabstand `9.20` uu | Übergang bis Nutzerentscheid |

Kickoff-/Trainingshöhe `93.25` und Wake-`−1 uu/s` zunächst behalten. Debug-Ring bleibt `91.25 + 6` (physikalische Referenz).

Akzeptanz: Physikalische Ruhehöhe bleibt `93.15`; keine Positionsänderung durch Sichtskalierung; bei freigegebener Skala 1.0 sichtbarer Abstand `1.90`; ohne Freigabe bleibt 0,92 und der Abstand wird als bekannte Darstellungsdifferenz dokumentiert; Ball fällt nach Nullgeschwindigkeits-Spawn zuverlässig; G0-/Screenshotänderungen nur mit Nutzerabnahme.

### P10h – Spin physikalisch und sichtbar getrennt abnehmen

`noBallRot=false` beibehalten; keine RL-Spinwerte dupliziert; Cap gegen `RLConst::BALL_MAX_ANG_SPEED` prüfen. Zuerst Tests (Quaternion-Roundtrip, Drehsinn aller Achsen, Cap nach RS-Schritt, Roll-/Drall-/Wandpralltest gegen direkten RS-Lauf, Reset nach Kickoff). Falls Slerp nachweislich einzige Abweichung: Server/Standalone darf sichtbare Rotation direkt aus `SimRot` übernehmen; Client bleibt bei Snapshot-Interpolation; keine zweite Langzeitintegration aus `AngVel`. Physik- und Sichtfix getrennt rückrollbar.

### P10i – Wand-, Rampen- und Tor-Messmatrix

Parametrisierte Kontakttests nach §2.3 ergänzen; effektive Ball-Weltmaterialwerte und Goal-Schwelle aus P10b nutzen; aktuelles Mesh als Integrationsreferenz behalten; **keine Produktivänderung an Segmentzahl oder Radien in diesem Paket**. Akzeptanz: kein Tunneling/offener Mesh-Übergang in den definierten Fällen (inkl. Ballmaxspeed); Adapter = direkter RS-Lauf mit gleichem Mesh; Goal nur im Torraum und einmalig; `goalBaseThresholdY = 5124.25` bleibt aktiv; spätere Geometrieänderung mit eigener Vorher/Nachher-Messung.

### P10j – Netz-/Fahrgefühl lokal und online bewerten

Protokoll unverändert; Netztest um Host-/Client-Sicht der Backendwahl und Eingangsfrequenz erweitern; messen: Zeit von Input bis Anwendung im Host-Sim-Schritt, Alter des zuletzt angewandten Inputs, Snapshot-Rate/Interpolationsalter soweit ablesbar, kurze Jump-Eingaben und Powerslide-Halten über LAN. Keine Client-Prädiktion in P10. Akzeptanz: `ProtocolVersion 3`, Netztest PASS, gleiches Host-Backend auf beiden Seiten, kein 50-ms-Intervall im Netzpfad, Host/Offline und Remote-LAN getrennt protokolliert; erst bei nachgewiesenem Remote-Problem Folgepaket mit Sequenz/Version 4/Prädiktion.

## 4. Kennzahlen und Testplan

### 4.1 Referenzarten und Toleranzen

Zwei Aussagen getrennt halten: **RL-Sollwert** (aus `RLConst`, RS-Default, RLBot-Quelle) und **Integrationsäquivalenz** (Adapter = direkter RS-Lauf mit identischem Zustand/Input). Technische Vergleichstoleranzen (keine RL-Physikwerte): Konfigurationsskalare `1e-4`; Adapter gegen RS `0.01 uu`, `0.01 uu/s`, `0.001 rad/s`, Quaternion-Dot `1e-5`; Ballruhehöhe `93.15 ± 0.05 uu`; bestehende Mesh-Lagetests `±30 uu`; reale Netz-Paketrate `60 ± 1` Sends/s, deterministische Takttests ohne Toleranz.

### 4.2 Neue Automation-Tests

| Testname | Soll und Quelle | Ist/Messgröße |
|---|---|---|
| `Blechfussball.Adapter.EffectiveRocketSimConfig` | Gravity `−650`, Ballmasse 30, Radius 91.25, Drag 0.03, Maxspeed 6000, Goal-Schwelle 5124.25 | effektive Mutatorwerte nach Init und nach ResetKickoff |
| `Blechfussball.Adapter.BallMassOverride` | Default `BALL_MASS_BT`; Scale 1.5 = 45 | effektive Masse Default/Testknopf |
| `Blechfussball.Input.Cadence60` | 60 Eingabeübergaben/s bei 60-Hz-Treiber | Poll-/Sendzahl, Inputalter |
| `Blechfussball.Input.JumpEdgeAndHold` | kein verlorener Edge; RS-Replay bei mehreren Haltezeiten inkl. 0.2 s | RS-Controlverlauf, Jump-Apex, Endzustand |
| `Blechfussball.Adapter.ControlSemantics` | BF Pitch +1 = Nase runter; Steer/Yaw/Roll-Richtungen | Boden-/Luftmatrix |
| `Blechfussball.Adapter.PowerslideReference` | identisch zu direktem RS-bool-Replay | Position, Geschwindigkeit, Yaw, Powerslide-Verlauf |
| `Blechfussball.RocketSim.FlightReference` | identisch zu direktem RS-Verlauf | tickweise Pos/Vel, Apex, Flugzeit, Landepunkt |
| `Blechfussball.RocketSim.CarBallReference` | Masse 30; identisch zu direktem RS-Kontakt | Car-/Ball-Δv, ExtraVel, AngVel, Kontaktposition |
| `Blechfussball.RocketSim.RestWakeReset` | `BALL_REST_Z = 93.15`; definiertes Reset-Verhalten | Ruhehöhe, Restgeschwindigkeit, Schlafzustand, Reset-AngVel |
| `Blechfussball.RocketSim.SpinReference` | `noBallRot=false`, Cap 6; direkter RS-Verlauf | Quaternion, AngVel, Drehsinn, Boden-/Wandrotation |
| `Blechfussball.RocketSim.ArenaContacts` | kein Tunneling; identisch zu direktem RS-Lauf mit BF-Mesh | Aufprallpunkt, Normal-/Tangentialgeschwindigkeit, AngVel |
| `Blechfussball.RocketSim.GoalContacts` | Schwelle 5124.25; Goal einmalig und nur im Tor | Goal-Callbacks, Ballposition, Pfosten-/Rückwandkontakte |
| `Blechfussball.Ball.VisualRestGap` | Skala 1.0 → 1.90 uu; 0.92 → 9.20 uu | sichtbarer Unterrand gegen Debug-Ring/Physik |
| `Blechfussball.Net.InputCadence` | ProtocolVersion 3, Host-Backendwahl, etwa 60 Hz Input | Host-/Clientwerte, Inputalter |

Alle neuen Tests haben zunächst den Ist-Stand „noch nicht gemessen“; keine Ergebnisse vorwegnehmen.

### 4.3 Bestehende Tests und Messwerte

| Test/Messwert | Behandlung |
|---|---|
| `Blechfussball.Adapter.BackendSwitch` | Erwartung fehlendes Flag → RocketSim; Fälle `legacy`, `rocketsim`, unbekannt, Case-Insensitivity ergänzen |
| `Step60Hz` | unverändert behalten |
| `HitVolumeThreshold` | nach Masse 30 mit demselben Replay neu messen; keine lineare Skalierung; Spielschwelle 20000 / Skala 1/120000 nicht automatisch ändern |
| 31 Legacy-Messwerte | nur mit explizitem `-physics=legacy` ausführen; unverändert vergleichen |
| RocketSim-Messungen ohne Ballkontakt | sollten durch reine Massenänderung unverändert bleiben; Abweichung untersuchen statt Expected Values anzupassen |
| G0-/Screenshot-Basis | nur bei P10g und ausdrücklicher visueller Nutzerabnahme aktualisieren |

### 4.4 Erwartete Auswirkungen von Ballmasse 45 → 30

| Messgruppe | Erwartung/Begründung |
|---|---|
| Effektive Ballmasse | ändert sich von 45 auf 30 |
| Auto-Ball-Δv, ExtraVel, Flugstart nach Treffer, kontaktinduzierter Spin | dürfen sich ändern; neue Werte aus demselben Replay, mit direktem RS-Lauf belegen |
| `HitVolumeThreshold` | kann sich über verändertes Peak-Δv ändern; `Strength` rechnet bereits mit 30, keine zweite Massenfaktor-Anpassung |
| Freier Ballfall `647.1 uu/s²` | sollte unverändert bleiben, sofern kein Autokontakt/anderer Initialzustand |
| Rückprall `0.343` gegen Boden/Wand ohne Auto | sollte unverändert bleiben; sonst Initialzustand/SetMutatorConfig-Nebenwirkung/Metrik prüfen |
| Ballruhehöhe `93.150`, Octane `17.032` | keine Änderung durch Ballmasse allein |
| GoalEvent `max X = 5216.3` | unverändert bei direkt gesetztem Ball; nach Autotreffer kann Verlauf wechseln |
| Gas `1002.1`, Boost-Peak `2300`, Sprung-/Air-Control-/Adapter-Fahrmesswerte | ballfrei: keine Änderung erwartet |
| 31 Legacy-Messwerte | keine Änderung zulässig |

### 4.5 Pflicht-Gates je Paket

1. `tools\physiktest.ps1`: mindestens bisherige 57 Tests plus neue Tests vollständig PASS.
2. Legacy-Gruppe explizit mit `-physics=legacy`: 31 Messwerte unverändert.
3. RocketSim-Smokes `-autotrain` und `--self-test`: ohne Physikflag PASS.
4. Nach P10a, P10c, P10e und P10j zusätzlich `tools\nettest.ps1`: PASS, ProtocolVersion 3.
5. Nach P10g nur mit Nutzerfreigabe: visuelle G0-Abnahme.
6. Bei einem Fehler zuerst das betroffene Paket zurücknehmen; keine Messwerte „auf Grün“ aktualisieren.

## 5. Abnahme durch den Nutzer

Vor Abnahme muss sichtbar/protokolliert sein: Backend RocketSim, Ballmasse 30, Eingabegerät, offline/Listen-Host/Remote-Client.

### Auto-Fahrt

| Bereich | Durch Automation belegt | Beobachtungsfrage |
|---|---|---|
| Gas, Bremse, Rückwärts, Boost | Car-only-Werte, Control-Mapping | direkte Beschleunigung oder Nachlaufen/Stocken? |
| Lenkung | Steer-/Yaw-Richtung, Inputfrequenz | reagiert das Auto bei kleinen Korrekturen sofort; Tastatur vs. Gamepad? |
| Kurzer/langer Sprung | Edge-Latch, Haltezeiten, 0,2-s-Replay | kurze und volle Sprünge zuverlässig unterscheidbar; gehen kurze Drücker verloren? |
| Doppelsprung/Flip | Controlfolge, RS-Referenz | Timing und Richtung reproduzierbar? |
| Powerslide | Bool-Hold/Release gegen RS-Referenz | Drift sauber ein-/aus, klebt es? |
| Air Control | Pitch/Yaw/Roll-Matrix | Nase hoch/runter und Rollrichtung korrekt; Air Roll am Gamepad auffindbar? |
| Online | Inputalter, Backendreplikation, Netztest | nur Remote-Client träge oder auch Listen-Host; auch im LAN ohne Last? |

### Ball

| Kategorie | Durch Automation belegt | Beobachtungsfrage |
|---|---|---|
| Flugkurve | effektive Gravity/Drag, direkter RS-Flugvergleich | lange Schüsse/hohe Bälle zu schnell/langsam/gebremst; erst nach Autokontakt? |
| Auto-Ball-Kontakt | Masse 30, feste Kontakt-Replays | leichte/harte Treffer plausibel; Berührungsbild vs. Richtungswechsel/Sound? |
| Wand/Tor | Ebenen, Ecken, Rampen, Rahmen, Torrückwand | wo/welcher Einfallswinkel wirkt falsch? |
| Ruhen/Absprung | Ruhehöhe, sichtbarer Abstand | schwebt der Ball sichtbar (Skala 0,92 oder 1,0)? |
| Spin/Rotation | `noBallRot=false`, Cap, Achsmapping, RS-Referenz | rollt der Ball richtig; sichtbare Drehung hinterher; überlebt Drall einen Kickoff? |

Abnahmereihenfolge: zuerst offline/Listen-Host, dann LAN-Client.

## 6. Offene Punkte/Fragen (max. 5)

1. Reproduktionskontext: Wurden die Symptome ausdrücklich mit `-physics=rocketsim` beobachtet? Offline, Listen-Host oder Remote-Client? Tastatur oder Gamepad? Welche konkreten Auto-Fahrt-Symptome bestehen?
2. Balloptik: Darf `BallVisualScale` nach Vorher/Nachher-Screenshot von 0,92 auf 1,0 geändert werden? Ohne Freigabe bleibt der sichtbare Ruheabstand 9,20 uu.
3. RocketSim-Quelltext im Spike-Klon: Drag-Anwendung, Powerslide-Auf-/Abbau aus `handbrake`, Ballrotation/Reibung, `SetMutatorConfig`-Nebenwirkungen, echte Bullet-Aktivierung als Alternative zum Wake-`−1 uu/s` prüfen.
4. Arenaquelle: Belegte und lizenzrechtlich zulässige Geometriedaten für die nicht-kreisförmige Boden-Wand-Rampe und die ungeprüfte Wand-Decke-Rampe? Sonst bleibt die Geometrie gekennzeichnete Näherung.
5. Netzreferenz: RPC-Zuverlässigkeit/-Ordnung und Snapshot-Erzeugung/-Rate prüfen; klären, ob nur LAN/direct-IP im Umfang ist oder trotz fehlender Prädiktion auch höherlatente WAN-Verbindungen RL-artig abgenommen werden sollen.

## 7. Risiken und Rollback je Paket

| Paket | Risiko | Rollback |
|---|---|---|
| P10a | Test-/Startskripte laufen unbeabsichtigt mit RocketSim statt Legacy; Tippfehler fallen auf RocketSim statt Legacy zurück | Parser-Default und `BackendSwitch`-Erwartung gemeinsam zurücksetzen; Legacygruppen weiterhin explizit starten |
| P10b | Kontakt-/Lautstärke-Messwerte ändern sich; vorschnelles Anpassen könnte zweiten Fehler verdecken | nur `BallMassScale` und zugehörige RS-Erwartungen zurücksetzen; Diagnose-Getter kann bleiben; Legacy unangetastet |
| P10c | dreifaches Input-Paketaufkommen; fehlerhafter Jump-Latch könnte Zusatzimpuls erzeugen | Sendeintervall und Latch getrennt zurücknehmen; RPC und Version 3 unverändert |
| P10d | keine Laufzeitänderung; spätere vorschnelle 120-Hz-Migration hätte breite Bot-/Timer-/Netzfolgen | kein Rollback nötig; bei 60-Hz-`FBFSim` und 120-Hz-RS bleiben |
| P10e | doppelte Pitch-Invertierung oder geänderte Gamepad-Belegung kann Fahren verschlechtern | Adaptervorzeichen und `DefaultInput.ini`/Poll-Mapping getrennt zurücksetzen; Vorzeichentests behalten |
| P10f | direkter RS-Vergleich kann falsche Arena-/Sollannahmen bestätigen | Testpaket lesend; begründeter Adapterfix isoliert rücknehmbar |
| P10g | Nutzer lehnt neue Balloptik ab; Entfernen des Wake-Hacks kann schlafende Bälle reaktivieren | Sichtskala nur mit Freigabe ändern und sonst zurücksetzen; Wake-Änderung separat zurücknehmen |
| P10h | direkte statt geglättete Sichtrotation kann ruckeln | nur Darstellungsänderung zum Slerp zurücknehmen; `noBallRot=false` und Physikfixes bleiben |
| P10i | nicht belegte Mesh-„Verbesserung“ könnte Abweichungen vergrößern | P10 enthält keine Mesh-Änderung; Generatorstand/CMF reproduzierbar behalten |
| P10j | Netzdaten könnten zeigen, dass 60 Hz für Remote-Clients nicht genügt; Prädiktion wäre großer Folgeeingriff | kein Prädiktions-/Protokolleingriff in P10; späteres Version-4-Paket, Rückfall auf Version 3 möglich |

**Gesamtempfehlung:** Zuerst P10a bis P10c abschließen. Danach anhand der Referenztests entscheiden, ob überhaupt noch Physikcode geändert werden muss. Tick-Vollmigration, Arenaumbau, Client-Prädiktion und geschützte Sichtskalen sind keine automatischen Folgeschritte.
