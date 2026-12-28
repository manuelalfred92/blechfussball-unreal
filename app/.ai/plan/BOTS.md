# Bot-Training – Plan (Pakete B1–B7)

Stand: 28.12.2026. Status und Nachweise stehen nur in `.ai\PLAN.md`.
Alle Werte mit „Startwert“ sind Vorschläge und **ungeprüft**; sie werden im genannten Paket gemessen und angepasst.

## Ziel
- Trainierte 1v1-Bots in den drei vorhandenen Stufen Leicht / Normal / Schwer, messbar unterschiedlich stark.
- Gleiche Physik für Bot und Mensch. Schwierigkeit entsteht nie durch Physik-Vorteile.
- Der Regel-Bot `BFBotAI` bleibt als Vergleichsgegner und Rückfallebene erhalten.

Nicht Teil dieses Plans: 2v2–4v4 mit trainierten Bots (erst nach B7), Bots im Online-Match, Daten oder Modelle aus Rocket League.

## Ausgangslage (28.12.2026 im Code gelesen)
| Befund | Stelle | Folge |
|---|---|---|
| `FBFSim` läuft ohne Welt und Grafik, `Step(Dt, Inputs)` nimmt Eingaben für alle Autos | `BFSim.h` | direkt als Trainingsumgebung nutzbar |
| `bTraining=true` steuert nur Slot 0 | `StepTrainingRocketSim` | fürs Bot-Training **nicht** verwenden, normales Match nutzen |
| `bHasJumped`/`bHasFlipped` kommen aus RocketSim, werden aber nicht nach `FSimCar` übernommen; `CanDoubleJump` bleibt dort im RocketSim-Betrieb `true` | `SyncFromPhysics` | Bot weiß nicht, ob er noch einen Flip hat; in B4 ergänzen |
| `DebugSetCar` setzt die Geschwindigkeit immer auf 0 | `BFSim.cpp` | für Startlagen mit Tempo in B4 erweitern |
| Arenen liegen in einer `TMap` ohne Sperre, Bullet ist mit `BT_THREADSAFE=0` gebaut | `BFRocketSim.cpp`, `BFRocketSim.Build.cs` | mehrere Arenen pro Prozess nur in **einem** Thread; mehr Tempo über mehrere Prozesse |
| Profil und Testknöpfe werden in `ABFGameMode::BeginPlay` gesetzt | `BFGameMode.cpp` | ohne GameMode müssen sie genauso gesetzt werden, sonst trainiert der Bot mit falscher Physik |
| Regel-Bot nutzt `FMath::FRand` (globaler Zufall) | `BFBot.cpp` | für wiederholbare Turniere auf `FRandomStream` mit Seed umstellen |
| Learning Agents 0.2 (experimentell, PPO, Shared-Memory- und Socket-Trainer) und `NNERuntimeBasicCpu` (experimentell) liegen der UE 5.9 bei | Engine-Plugins | kein eigener PPO-Code nötig, falls B3 besteht |
| Rechner: RTX 5090 Laptop 24 GB, 24 Kerne, 63 GB RAM, 865 GB frei; Python 3.13 über `uv` | gemessen | reicht für kleine Netze |

## Grundentscheidungen
1. **Weg L (bevorzugt): Learning Agents.** Trainer und Netz-Ausführung sind in der Engine, kein Modell-Export nötig.
   **Weg E (Ersatz):** eigenes PPO in PyTorch (`uv`-Umgebung unter `training\bots\`), Anbindung über lokalen Socket, Ausführung im Spiel über NNE. Nur, wenn B3 mit Weg L scheitert; vorher den Nutzer fragen.
2. **Eine gemeinsame Bot-Schicht:** Beobachtung und Aktion werden im Training und im Spiel vom selben C++-Code berechnet.
3. **Getrennte Module:** Trainingscode in ein eigenes Modul, das nicht im Shipping-Build landet.
4. **Physik einfrieren:** Vor B5 legt der Nutzer Profil und Testknöpfe fest (Vorschlag: `rl_nah`, Hitbox-Modus 0, alle Skalen 1,0). Spätere Änderungen an Physik, Arena oder Hitbox: Turnier wiederholen, bei Einbruch nachtrainieren.

## Pakete

### B1 – Bot-Turnier ohne Grafik
Aufgabe:
- Commandlet `BFBotArena` (`-run=BFBotArena -A=rule:2 -B=rule:0 -Matches=200 -Seed=1 -Out=<csv>`) und Skript `tools\botarena.ps1`.
- Profil und Testknöpfe über eine gemeinsame Funktion setzen, die auch `ABFGameMode::BeginPlay` nutzt.
- Bot-Schnittstelle, hinter der Regel-Bot und später der trainierte Bot stecken. `Think()` liefert weiterhin `FBFInput`.
- Regel-Bot auf `FRandomStream` umstellen. Seitenwechsel nach der Hälfte der Partien.
- Statistik je Partie: Tore, Eigentore, Schüsse, Ballkontakte, Kontakte in der Luft, Durchschnittstempo, Boostverbrauch, Hängenbleiben (Startwert: Tempo unter 100 uu/s länger als 3 s), Abbruch bei NaN oder Position außerhalb der Arena.

Fertig, wenn:
- 200 Partien ohne Absturz, NaN oder Auto/Ball außerhalb der Arena laufen;
- gleicher Seed zweimal dieselbe CSV ergibt;
- `rule:1` gegen sich selbst keinen Seitenvorteil zeigt (400 Partien, 50 % ± 5 Prozentpunkte, Unentschieden als halber Sieg);
- `physiktest.ps1` weiterhin besteht (neue Tests in `$Expected` eintragen).

Nutzen auch ohne KI-Training: findet Hänger und Physikfehler automatisch.

### B2 – Regel-Bot und Stufen messbar machen
Aufgabe: Die fest verteilten Stufenwerte aus `BFBot.cpp` in eine Struktur `FBFBotSkill` ziehen, offensichtliche Schwächen beheben (Hängenbleiben, Anstoß, Boost-Pads holen), Stufen per Turnier abstimmen.

Fertig, wenn: Schwer gegen Normal und Normal gegen Leicht jeweils 65–85 % der Punkte holen (400 Partien) und Hängenbleiben gegenüber B1 sinkt. Fahrgefühl beurteilt der Nutzer.

### B3 – Machbarkeit und Tempo (Entscheidungspunkt)
Aufgabe:
1. Durchsatz messen: 1, 16, 64 Arenen in einem Prozess, danach 1, 4, 8, 16 Prozesse. Ausgabe: Bot-Entscheidungen pro Sekunde.
2. Learning Agents in einer kleinen Probe anbinden: Auto soll nur zum ruhenden Ball fahren.
3. Prüfen: Training headless (`-nullrhi`), Speichern/Laden, Netz-Ausführung, Shipping-Build mit `package.ps1`, ob mehrere Prozesse einen Trainer speisen können, VRAM-Bedarf neben dem geladenen Sprachmodell.

Fertig, wenn: Der Probe-Bot erreicht den Ball in mindestens 90 % von 200 Zufallslagen binnen 10 s, ein Zufallsnetz deutlich seltener, und das geladene Netz im Shipping-Build läuft.
Danach Bericht an den Nutzer: Weg L oder E, gemessener Durchsatz, daraus berechnete Trainingsdauer.

Rechenhilfe: Dauer = Entscheidungen / Durchsatz. Beispiel: 100 Mio. bei 5.000/s ≈ 5,6 h, bei 20.000/s ≈ 1,4 h. Das ist nur Rechnung, keine Prognose; der Bedarf für einen guten 1v1-Bot kann ein Vielfaches davon sein.

### B4 – Trainingsumgebung 1v1
**Takt:** Entscheidung alle 4 Sim-Schritte (15 Hz), Eingabe dazwischen halten.

**Beobachtung** (aus Sicht des eigenen Teams; für Team 1 um 180° um Z gedreht, normiert), 100 Werte:
| Teil | Werte |
|---|---|
| Eigenes Auto: Position, Tempo, Vorne, Oben, Drehung (15), Boost, Bodenkontakt, Flip verfügbar, Supersonic | 19 |
| Gegner: dieselben 15, Bodenkontakt, Supersonic, aktiv (kein Boost, den sieht der Mensch auch nicht) | 18 |
| Ball: Position, Tempo, Drehung | 9 |
| Ball und Gegner relativ in Auto-Koordinaten: Position, Tempo | 12 |
| 34 Boost-Pads: verfügbar oder Restzeit | 34 |
| Letzte Aktion | 8 |

**Aktion:** eine Auswahl aus fester Tabelle mit 90 sinnvollen Kombinationen (24 Boden, 66 Luft) statt freier Achsen. `Pitch` +1 heißt in BF „Nase runter“.

**Episode:** Ende bei Tor; Abbruch nach 30 s ohne Ballkontakt oder nach 120 s. Abbruch und echtes Ende getrennt an den Trainer melden. Countdown und Torpause überspringen.

**Startlagen (Startwert):** 40 % Anstoß, 40 % zufällig am Boden, 20 % Ball in der Luft; Boost zufällig 0–100.

Tests: Spiegelung (Team 0 und gedrehtes Team 1 liefern gleiche Beobachtung, auch bei Pads), Wertebereich ohne NaN, Aktionstabelle ohne Duplikate, Flip-Zustand nach Sprung/Flip/Landung korrekt, gleiche Beobachtung in Turnier und Spiel.

Fertig, wenn: diese Tests und `physiktest.ps1` bestehen, die 31 Messwerte unverändert sind und 1 Mio. Zufallsentscheidungen ohne Fehler laufen. Änderungen an `FBFSim` gehen nach E4 in die Gegenprüfung.

### B5 – Training in Stufen
Netz: Startwert 3 Schichten zu 256. PPO-Startwerte: Discount 0,995 (≈ 9 s Halbwertszeit bei 15 Hz), Entropie 0,01 (Plugin-Standard ist 0), GAE 0,95, Clip 0,2, mindestens 50.000 Schritte je Iteration (Standard 10.000).

| Stufe | Gegner | Belohnung (Schwerpunkt) | Weiter, wenn |
|---|---|---|---|
| T1 Ball treffen | steht still | Tempo zum Ball, Ballkontakt | Ballkontakt in ≥ 90 % der Episoden |
| T2 Tore schießen | Regel-Bot Leicht | Ball Richtung Tor, Schusshärte, Tor | ≥ 70 % gegen `rule:0` |
| T3 Spielen | 80 % aktueller Stand, 20 % ältere Stände | Tor/Gegentor dominiert, wenig Boost-Haushalt | ≥ 80 % gegen den besten Regel-Bot |
| T4 Verfeinern | wie T3 | fast nur Tor/Gegentor; Luftkontakte nur bei Bedarf | drei Messungen ohne Fortschritt |

Regeln:
- Belohnungen klein halten und einzeln protokollieren; Tor = +1, Gegentor = −1 als Maßstab.
- Regelmäßig Stand sichern und automatisch Turnier gegen Regel-Bots und ältere Stände fahren. Es zählt das Turnier, nicht die Belohnungskurve.
- Bei seltsamem Verhalten (Kreisen, Ball nur antippen) zuerst die Belohnung prüfen. Nach zwei erfolglosen Änderungen anhalten und Ursache eingrenzen.
- Jeder Stand bekommt eine Begleitdatei: Physikprofil und Skalen, Hitbox-Modus, Beobachtungsversion, Seed, Trainingsschritte, Turnierergebnis.
- Ablage `training\bots\runs\` (nicht versionieren); nur ausgewählte Stände kommen nach `Content\Bots\`.

### B6 – Einbau und Schwierigkeitsstufen
Aufgabe: Trainierten Bot hinter die Bot-Schnittstelle setzen und die drei Menüstufen belegen. Startwerte:

| Stufe | Trainingsstand | Reaktionsverzögerung | Fehlerquote (zufällige/zweitbeste Aktion) |
|---|---|---|---|
| Leicht | früh (Ende T2) | 270 ms | 15 % |
| Normal | mittel (T3) | 130 ms | 5 % |
| Schwer | bester Stand | 0 ms | 0 % |

- Verzögerung in ganzen Entscheidungsschritten (67 ms).
- Netz fehlt oder passt nicht zu Physikprofil/Beobachtungsversion: Regel-Bot nehmen und Warnung loggen.
- Schalter `-bf.Bot=rule|trained` zum Vergleichen.

Fertig, wenn: benachbarte Stufen 65–85 % auseinanderliegen (400 Partien), 7 Bots in 4v4 weniger als 1 ms CPU je Bild brauchen (dort weiterhin Regel-Bots, Messung nur als Reserve), `physiktest.ps1`, `nettest.ps1` und `-autobot` bestehen und die Shipping-EXE ein Bot-Match spielt.

### B7 – Abnahme durch den Nutzer
Je Stufe drei Partien 1v1. Fragen: Ist Leicht schlagbar? Ist Schwer fordernd, aber nicht unfair? Wirkt das Verhalten menschlich? Danach nur Verzögerung, Fehlerquote oder Trainingsstand nachstellen, nicht die Physik.

## Rollen
- **`developer` (lokal):** B1, B2, B4, B6 in kleinen Schritten.
- **`tester` (lokal):** Turniere starten, CSV auswerten, Auffälligkeiten melden.
- **Training:** läuft als eigener Prozess, nicht im Sprachmodell. Passt es nicht neben das Sprachmodell in den VRAM, entlädt der Nutzer dieses sichtbar in Unsloth.
- **Nutzer:** Physik einfrieren (vor B5), Weg L/E nach B3, Abnahme B7.

## Risiken
| Risiko | Gegenmaßnahme |
|---|---|
| Learning Agents ist experimentell und könnte im Shipping-Build scheitern | Prüfung schon in B3, Ersatz Weg E |
| Simulation zu langsam (ein Thread, Kopieren der Zustände) | in B3 messen, dann mehrere Prozesse oder schlankere Zustandsabfrage |
| Physik wird nach dem Training geändert | Begleitdatei, Versionsprüfung, Turnier nach jeder Physikänderung |
| Bot nutzt Physikfehler aus | als Fund melden; Fehler beheben, danach nachtrainieren |
