# P11 – Arbeitspakete für `developer` (nach Fahrtest-Feedback 13)

Stand: 25.12.2026. Leitung: Orchestrator (DeepSeek V4.1 Flash). Umsetzung: `developer` (Muse-Glimmer 1.5).
Projekt: `C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app` (HEAD `bc1852a`, alles uncommitted).

## Rückmeldung des Nutzers
1. Fühlt sich nicht mehr so träge an (Anzeige-Interpolation aus Feedback 12 behalten).
2. Dreh- und Angelpunkt stimmt immer noch nicht.
3. Ball weit weg und/oder sehr hoch: Kamera sitzt vor bzw. im Auto, Auto nicht mehr zu sehen.
4. Hitbox passt nicht zur Optik. Entscheidung: Hitbox vergrößern.
5. Ball fühlt sich zu leicht an.
6. Arena wirkt **zu klein**.
7. Beschleunigen und Bremsen sind **gut** (nicht anfassen). **Lenken, Flip und Springen** wirken falsch, weil das Auto zu leicht wirkt.
8. Bestätigt am 25.12.2026, in Kenntnis der Folgen: **große Hitbox behalten**, Modell nicht verkleinern.
9. 26.12.2026: **Arena muss 15 % größer werden** – alles horizontal (Länge, Breite, Torbreite/-tiefe, Boostfelder, Anstoß, runde Ecken) mit demselben Faktor; Höhe 2048 und Torhöhe 642,775 bleiben. Arena direkt nach P11-5-Code umsetzen.

Bereits erledigt (nicht noch einmal bauen): Anzeige-Interpolation (`BFRenderInterp.h`), 60-FPS-Limiter (`BFApplyDevFrameLimit`, `-bf.MaxFPS=<n>`, 0 = unbegrenzt, nicht in Shipping, `-autoshot` ohne Angabe unbegrenzt).

## Schritt 0 – Muse-Glimmer laden (macht die LEITUNG, nicht `developer`)
`developer` läuft selbst auf Muse-Glimmer und kann sich daher nicht selbst laden. Vor der ersten Delegation:

```powershell
$s = "$env:LOCALAPPDATA\Programs\Strata\control\bin\strata.cmd"
& $s launch --model nvfp4 --family glimmer --context 128k --vision on --tune skip --access local --port 18500 --no-tui --yes
& $s launch --status      # erwartet: nvfp4-128k: ready at http://127.0.0.1:18500
& $s launch --stop        # vor jedem Fahrtest: entladen
```
- Der Befehl ist nur mit `--plan` geprüft (Modell vorhanden, kein Download), noch nicht ausgeführt.
- Nie `--show-key` und nie `strata-endpunkt.ps1` ausführen (geben einen Schlüssel aus).
- Das Modell belegt ca. 23 von 24,5 GB Grafikspeicher. **Nie gleichzeitig mit einem Fahrtest des Nutzers geladen lassen.** Ablauf je Paket: laden → umsetzen → Build und Tests → `--stop` → Nutzer fährt.

## Regeln für alle Pakete
- Reihenfolge (Nutzerentscheidung 26.12.2026): P11-1, P11-2, P11-5-Code, P11-6, P11-3 umgesetzt; **jetzt P11-7 (Arenadach +15 %, Dach-Hitbox mit Octane-Trägheit, BallHitScale) umsetzen; danach Fahrtests: Standard (Dach/Trägheit), BallHitScale 1,3, danach offene P11-5-Fahrtests.** Ein Paket pro Auftrag, danach Fahrtest. Nichts vorziehen. P11-3 kommt nach P11-5, damit Sprung und Flip zuerst ohne den Hitbox-Einfluss beurteilt werden. P11-6 wurde vorgezogen, damit die Physik-Fahrtests schon auf der endgültigen Arenagröße stattfinden.
- Vor jedem Build muss `UnrealEditor` geschlossen sein. Ein laufendes Spiel des Nutzers nicht ungefragt beenden.
- Physikänderungen nur über Schalter, deren Standard dem heutigen Verhalten entspricht. Neuer Standard erst nach Zusage des Nutzers.
- Pro Fahrtest genau **eine** Physikeinstellung ändern.
- `ProtocolVersion` bleibt 3. Keine Commits.
- Kommandozeilenwerte wie `BFParseSteerScaleFromCommandLine` lesen (der Punkt in `-bf.X=` wird von der Engine zerlegt).
- Dateien als UTF-8 schreiben. Keine Umlaute per PowerShell-Pipe an `node` schicken, sie werden zu `?`.
- Nach zwei erfolglosen Versuchen: Paket `blockiert`, Ursache notieren, Nutzer fragen.

Pflichtprüfung je Paket:
```powershell
tools\physiktest.ps1   # Basis: 67/67 Tests, 31 Messwerte. Neue Tests in $Expected eintragen
tools\nettest.ps1      # erwartet NETTEST PASS
```
Bei P11-3, P11-4 und P11-5 zusätzlich Gegenprüfung durch `tester` und `reviewer` (Entscheidung E4). Hat `reviewer` keinen Zugriff auf den Ordner, gibt die Leitung ihm den Diff.

---

## P11-1 Ballkamera: Auto bleibt immer im Bild
**Dateien:** `BFCameraPawn.cpp/.h`, neu `BFCameraRig.h` (weltfreie Rechnung), neuer Test `Camera.BallCamFraming`.

**Ursache (belegt):**
- `LookAtTarget` richtet die Bildmitte immer auf den Ball. Das Auto liegt fest ca. 25° unter der Kamera, der halbe vertikale Bildwinkel ist nur 25,5°. Sobald der Ball höher als die Kamera ist, fällt das Auto unten heraus.
- Die Stufen `{1, .75, .55, .35, .18, 0}` enden bei 0, also **im Auto**. Stufe 0,18 ist am Boden nie gültig, weil `Z > 120` verlangt wird. Das passiert nahe der Wand, also typischerweise wenn der Ball weit weg ist.
- `InsideField` rechnet noch mit 45°-Ecken (`8010`), die Arena hat runde Ecken (R 1152).

**Umsetzung (nur Ballkamera):** Referenz in `.ai\plan\p11\kamera_regel.js`, Funktion `neu`, Parameter `EM=48, LM=200, M=20`.
1. Drehzentrum `F = Orbitzentrum + (0,0,20)`. Kamera auf einer Kugel um `F`, gegenüber dem Ball: Radius `L = hypot(CameraDistance, CameraHeight)`, Höhenwinkel `e0 = clamp(atan(H/D) - 0.6*max(0, Ballhöhenwinkel), -5°, atan(H/D))`. Bei hohem Ball sinkt die Kamera also.
2. Stufenlos bis zur Arenagrenze verkürzen (Bisektion, Rand 20 uu, runde Ecken aus `BFConfig`/`BFArenaGeometry`). Ist der Abstand unter 300, steiler stellen (bis 48°), danach notfalls weiter, bis mindestens 200 erreicht sind. Nie Abstand 0.
3. Blick zum Ball, aber nur so weit, dass das Auto höchstens 80 % unter der Bildmitte liegt: `pitch = clamp(zumBall, -e-K, -e+K)`, `K = atan(0.8*tan(vFOV/2))`. Die feste Klemmung -30…35° entfällt hier. vFOV aus dem echten Seitenverhältnis des Viewports.
4. Gier-, Höhenwinkel und Abstand einzeln glätten (kürzester Winkelweg), daraus Position **und** Blick bestimmen. Heute ist nur die Position geglättet. Bei horizontalem Ballabstand unter 150 uu den letzten Gierwinkel halten.
5. Autokamera: dieselbe stufenlose Klemmung statt der Stufen, sonst unverändert.

**Gerechnet (621.480 Stellungen, 16:9, Einstellungen des Nutzers 650/303,6/80,5):**

| | heute | Vorschlag |
|---|---|---|
| Auto im Bild | 43,4 % | 99,2 % |
| Auto und Ball im Bild | 43,3 % | 91,5 % |
| Kamera im Auto | 12,5 % | 0 % (Mindestabstand 200) |

Grenzfall: Ball fast senkrecht über dem Auto. Dann hat das Auto Vorrang, der Ball darf oben aus dem Bild.

**Abnahme:** Test über ein Raster wie in der Referenz: Auto ≥ 99 %, beide ≥ 90 %, Abstand nie unter 200. Zeitverlauf „Ball fliegt mit 1000 uu/s über das Auto“: Gierrate höchstens 400°/s bei 60 und 144 FPS (heute 670–1085°/s). Fahrtest: Ball weit, Ball hoch, Auto an eigener Torwand und Seitenwand.

---

## P11-2 Dreh- und Angelpunkt
**Dateien:** `BFConfig.h`, `BFCarActor.cpp/.h`, `BFCameraPawn.cpp`, `BFGameMode.cpp` (Spawn), `Tests\BFCameraOrbitTests.cpp`.

**Ursache:** Es sind zwei Fehler, frühere Runden haben immer nur einen behandelt.
- **Längsversatz fehlt:** Das Modell ist mittig auf `SimPos` gesetzt. `SimPos` ist aber der Schwerpunkt, und Hitbox-Mitte (+13,876) sowie Achsmitte (+8,75) liegen davor. Die Achsmitte des Modells liegt bei -4,43. Das Modell sitzt also ca. 13–14 uu zu weit hinten.
- **Versatz nach Welt-oben ist falsch** (Feedback 11): An der Wand steckt das Modell ca. 24 uu in der Fläche, an der Decke ca. 47 uu. In Flips dreht es um einen anderen Punkt als die Physik.

**Messung in RocketSim (Octane, Lenken am Boden):** Punkt ohne seitliche Bewegung, gemessen ab `SimPos`: ca. -1 bis -4 uu bei 570–640 uu/s, ca. +34 bis +40 uu bei Vollgas. Das Auto dreht also real um einen Punkt am oder **vor** dem Schwerpunkt, und das Heck schwenkt bei Tempo aus. Dieser Rest ist Physik und kein Anzeigefehler.

**Umsetzung:**
1. Actor-Ursprung = angezeigte `SimPos`, Actor-Drehung = `SimRot`. Modell, Räder, Naben und Flamme starr mit lokalem Versatz `CarVisualOffset = (13.876, 0, 23.69)`. NameTag und Debug-Text ebenso. Debug-Hitbox und -Räder ohne Ausgleich direkt an ihre echten lokalen Werte.
2. Kamera folgt weiter dem ruhigen Punkt `SimPos + (0,0,23.69)` in Welt-Hochachse, **nicht** der Modellmitte, sonst wackelt sie bei Flips. Er muss aus der interpolierten Position kommen.
3. Schalter `-bf.CarPivot=0|1`: 0 = heutiges Verhalten, 1 = neu. Standard in diesem Paket 1, weil reine Optik.
4. Tests anpassen: Weltpunkt = `SimPos + Rot·(Versatz + V)` für Boden, Wand, Decke und Flip. Modellunterkante liegt in allen vier Lagen auf der Fahrfläche (±1 uu).

**Abnahme:** Tests grün. Bilder mit `-bf.ShowHitbox=1`: Boden, Wand, Decke, mitten im Flip. Das Modell steckt nirgends in der Fläche. Danach Fahrtest 0 gegen 1.
**Falls der Nutzer weiter unzufrieden ist:** nicht noch einen Versatz raten, sondern Situation erfragen (Lenken am Boden, Flip, Luftrolle, Wand) und dort messen.

---

## P11-3 Auto 10 % größer inkl. passender Hitbox (Nutzerentscheidung 26.12.2026; ersetzt früheren Entwurf 190×106×49)
**Nutzer:** „das auto sollte noch 10% grösser inkl hitbox“; Entscheidung per Formular: **Optik ×1,10 und Hitbox passend dazu** (nicht nur Octane ×1,10). Reine Sicht- + Hitbox-Anpassung; Masse, Schwerkraft, Sprung, Boost, Reibung bleiben unverändert; ProtocolVersion bleibt 3.

**Sollmaße (aus dem Modell abgeleitet, `CarVisualScale = 1.1`):**
- Sichtmodell: 209 × 116,6 × 89,5 uu (vorher 190 × 106 × 81,4). Unterkante bleibt auf dem Boden: Modellmitte `CarVisualCenterZ = 40,7·1,1 − 17,01 = 27,76` uu über SimPos (vorher 23,69); `CarVisualOffset` lokal (13,876, 0, 27,76). Kamera-Orbitzentrum wandert mit (`SimPos + (0,0,27,76)` Welt-oben), Tests anpassen.
- `CarVisualRoofZ()`/NameTag/Debug-Text müssen mit der Skalierung über dem Dach liegen (CarUserRoofZ·VS).
- **Hitbox Modus 1 (neu, Standard):** 209 × 116,6 × 57,1 uu; Versatz (13,876 / 0 / 43,95); Unter-/Oberkante ab SimPos 15,4 / 72,5 (Oberkante auf dem Skalierungsdach 89,5 über Boden, Unterkante wie geplant 14 uu über Octane-Unterkante gegen Rampen-Schleifen). Räder bleiben Octane (unverändert). Modus 0 = Octane (120,507 × 86,699 × 38,659; Versatz 13,876/0/20,755).

**Umsetzung:**
1. BFConfig: `CarVisualScale = 1.1f`, `CarVisualCenterZ`/`CarVisualOffsetZ` = 27,76; Modell- und Hitboxkonstanten aus denselben Basismaßen ableiten (209/116,6/57,1; Offset 13,876/0/43,95). `CarVisualBottomZ`/`CarUserRoofZ` bleiben Modell-Basiswerte; Dach in Welt über VS.
2. BFCarActor: Geometrie skaliert über VS (Karosserie, Räder, Naben, Flamme, NameTag, Debug-Text); Raddrehung nutzt Radius·VS bereits. `CarVisualRoofZ()` skaliert. Debug-Hitbox (`-bf.ShowHitbox=1`) zeigt die aktive Hitbox (Modus 0/1), Debug-Räder bleiben Octane.
3. Schalter `-bf.HitboxMode=0|1`: **Standard 1** (Nutzerentscheidung), 0 = Octane. Parser wie CarPivot/SteerScale (URL-Form, ungültig → 1), einmal loggen `bf.HitboxMode=…`; zentral in `ABFGameMode::BeginPlay`, an BFRS vor `AddOctaneCar` übergeben (Host entscheidet).
4. RocketSim-Modul `BFRocketSim`: `Set/GetHitboxMode`; in `AddOctaneCar` bei Modus 1 Kopie von `CAR_CONFIG_OCTANE`, nur `hitboxSize = Vec(209.f, 116.6f, 57.1f)` und `hitboxPosOffset = Vec(13.876f, 0.f, 43.95f)` setzen; Räder/Konfiguration sonst unverändert. Kein ThirdParty-Umbau.
5. Tests: neuer Test `Adapter.HitboxMode` (Parser/Standard 1; effektive Hitbox/Größe; Ruhehöhe 17,03 ±0,1; Flips landen auf Rädern, Fliphöhen protokollieren; Rampe 500/1400/2300 uu/s ohne Hängenbleiben; Ballkontakt bei 1400 uu/s mit Modus 0/1 protokollieren). Modus 0 muss numerisch Octane-Referenz bleiben; bestehende Tests, die Octane-Werte erwarten (z.B. AirRoll/Reference), Modus explizit setzen oder Erwartungen begründet anpassen. `Camera.OrbitCenter` auf VS 1,1/CenterZ 27,76 umstellen. `tools\physiktest.ps1` Testliste/Kommentar aktualisieren; 31 Legacy-Messwerte unverändert (Legacy nutzt eigene Car-Konstanten; Hitbox gilt nur RocketSim).
6. Messung vor Fahrtest: Flips (vorwärts/rückwärts/seite, kurzer/langer Sprung) Höhe/Landung mit Modus 1 vs 0, Rampenfahrt, Ballkontakt 1400/2200 uu/s (Balltempo/Winkel) – Werte dem Nutzer nennen (größere Hitbox kann flache Flips höher schleudern und Ballkontakt verändern).
7. Pflichtprüfung: Build, `tools\physiktest.ps1` PASS, `tools\nettest.ps1` PASS; Gegenprüfung durch `tester` und `reviewer` (P11-3 = Physik). Kein grafisches UnrealEditor, solange Muse-Glimmer geladen ist.

**Abnahme:** Modus 0 numerisch unverändert; Modus 1 Ruhehöhe 17,03 ±0,1, alle Flips landen auf Rädern, Rampe ohne Hängenbleiben, Fliphöhen/Ballkontakt protokolliert; Build/Physiktest/Nettest PASS; `tester`+`reviewer` bestätigen. Fahrtest: Auto-Optik +10 %, Hitbox passt (ShowHitbox), Ballkontakt/Flips.

---

## P11-4 Ball weniger leicht
**Dateien:** `BFRocketSim.h/.cpp` (neben `SetBallMassScale`), `BFPhysics*.h/.cpp`, `BFGameMode.cpp`, neuer Test `Adapter.BallHitScale`.

**Befund:** Fall (645–647 statt 650 uu/s²) und Rückprall (0,600) stimmen mit der Referenz überein und bleiben. Masse wirkt schwach, der RocketSim-Zusatzimpuls stark. Schuss auf ruhenden Ball, Tempo in uu/s:

| Einstellung | Auto 1400 | Auto 2200 |
|---|---|---|
| Masse 30, Zusatz 1,0 (RL) | 1785 | 2820 |
| Masse 45 (`BallMassScale 1.5`) | 1717 (-4 %) | 2710 (-4 %) |
| Masse 60 | 1657 (-7 %) | 2614 (-7 %) |
| Masse 30, Zusatz 0,8 | 1628 (-9 %) | 2582 (-8 %) |
| Masse 30, Zusatz 0,6 | 1470 (-18 %) | 2343 (-17 %) |

**Umsetzung:** `-bf.BallHitScale=<0.3..1.5>`, Standard 1,0, setzt `MutatorConfig.ballHitExtraForceScale` vor dem Hinzufügen der Autos. In die Diagnose `GetEffectiveMutatorConfig` aufnehmen. Masse, Schwerkraft und Rückprall nicht ändern.

**Abnahme:** 1,0 bytegleich zum heutigen Ergebnis; 0,8 senkt den Schuss bei 1400 uu/s um 9 ± 1 %. Fahrtest: A = 1,0 gegen B = 0,8, beide mit `BallMassScale=1.0`, `SteerScale=1.0`, gleicher `HitboxMode`. Werte unter 1,0 weichen bewusst von Rocket League ab.

---

## P11-5 Auto schwerer wirken lassen: Lenken, Springen, Flip
**Dateien:** `BFRocketSim.h/.cpp` (neben `SetBallMassScale`), `BFPhysics*.h/.cpp`, `BFGameMode.cpp`, `BFMenuWidget.cpp`, neuer Test `Adapter.GravityScale`.

**Befund:** Die Werte entsprechen RocketSim. „Schwerer“ ist also eine bewusste Abweichung. **`carMass` nicht verwenden:** 270 statt 180 ergab bei Sprung, Flip und Lenkung exakt dieselben Werte.

| Einstellung | Sprung kurz | Sprung lang | Flip (Höhe / Landung) |
|---|---|---|---|
| RL | 72 uu / 0,91 s | 215 uu / 1,66 s | 90 / 1,12 s |
| Automasse 270 | 72 / 0,91 | 215 / 1,66 | 90 / 1,12 |
| **Schwerkraft 1,15** | 63 / 0,78 | 183 / 1,43 | 85 / 1,08 |
| Schwerkraft 1,3 | 56 / 0,69 | 159 / 1,26 | 81 / 1,05 |
| Sprungkraft 0,85 | 51 / 0,75 | 149 / 1,38 | 71 / 1,08 |

| Lenkung bei Vollgas, voller Einschlag | Drehrate | Radius |
|---|---|---|
| `SteerScale` 1,0 | 2,23 rad/s | 572 |
| **`SteerScale` 0,85** | 1,87 rad/s | 717 |
| `SteerScale` 0,7 | 1,53 rad/s | 915 |

**Umsetzung und Reihenfolge (je ein eigener Fahrtest):**
1. **Lenken, ohne Code:** `-bf.SteerScale=0.85` gegen 1,0. Werte unter 1 wirken auch bei Vollausschlag und Tastatur. Das frühere 1,2 war eine Reaktion auf die ruckelnde Anzeige und ist überholt.
2. **Springen und Flip:** neuer Schalter `-bf.GravityScale=<0.8..1.5>`, Standard 1,0, setzt `MutatorConfig.gravity` vor dem Hinzufügen der Autos. Test 1,15 gegen 1,0. **Wirkt auch auf den Ball:** Er fällt schneller (aus 1000 uu gerechnet 1,56 statt 1,67 s), die Rückprallhöhe bleibt. Das passt zu „Ball zu leicht“, darum **vor** P11-4 testen. Bots und Boostflug mitprüfen.
3. Beschleunigung, Bremsen, Boost und `carMass` nicht ändern.
4. Menütext korrigieren: Air Roll liegt auf dem rechten Stick, nicht auf LB/RB.

**Abnahme:** 1,0 bytegleich zum heutigen Ergebnis. Bei 1,15 kurzer Sprung 63 ± 2, langer Sprung 183 ± 4 uu. Tempo nach 1 s Vollgas unverändert (± 1 %). Gegenprüfung durch `tester` und `reviewer`.
Messprogramm: `p11\rocketsim_messung_auto.cpp`.

---

## P11-6 Arena 15 % größer (Nutzerentscheidung 26.12.2026, vorgezogen)
**Nutzer:** „stand jetzt muss die Arena etwas größer werden.“ Entscheidung: **15 %, alles horizontal** – Länge, Breite, Torbreite/-tiefe, Boostfelder, Anstoß, runde Ecken. **Höhe bleibt 2048 uu, Torhöhe bleibt 642,775 uu** (RocketSim hat die Deckenhöhe fest eingebaut; kein Bibliotheksneubau). Reine Geometrie-/Layoutänderung: Masse, Schwerkraft, Sprung, Boost, Reibung usw. unverändert; `ProtocolVersion` bleibt 3.

**Neue Sollmaße** (eine Quelle: `ArenaHorizontalScale = 1.15` in BFConfig, Basismaße × Faktor):

| Wert | alt | neu |
|---|---|---|
| FieldHalfLength | 5120 | 5888 |
| FieldHalfWidth | 4096 | 4710.4 |
| FieldHeight | 2048 | 2048 (unverändert) |
| GoalHalfWidth | 892.755 | 1026.66825 |
| GoalHeight | 642.775 | 642.775 (unverändert) |
| GoalDepth | 880 | 1012 |
| Eckenradius (rund) | 1152 | 1324.8 |
| CornerSum (Legacy 45°) | 8064 | 9273.6 |

**Umsetzung:**
1. **BFConfig:** Basismaße × `ArenaHorizontalScale`; Eckradius und CornerSum aus derselben Quelle ableiten. Hartkodierte 1152 in `BFArenaGeometry.h`/`BFArenaGeometry.cpp` und `BFCameraRig.h` durch die neue Konstante ersetzen.
2. **Kollisionsmesh (`BFArenaGeometry`):** skaliert über die Konstanten (Dreiecks-/Punktzahl bleibt 3592/1912). **Mesh-Cache beachten:** `Saved\BFRocketSim\meshes\soccar\bf_arena_soccar.cmf` existiert bereits und wird von `FBFPhysicsRocketSim::Init` nur exportiert, wenn die Datei fehlt – sonst würde das alte Mesh geladen. Pfad versionsbehaftet (z. B. `bf_arena_soccar_s115.cmf`) oder bei abweichenden Grenzen neu exportieren; alte Datei liegen lassen.
3. **RocketSim-Konfiguration (ohne Bibliotheksneubau):** In `BFRS::CreateArena`/`FBFPhysicsRocketSim`:
   - `ArenaConfig.minPos/maxPos` an die neuen Maße (RS.x = −BF.Y, RS.y = BF.X, inkl. Torraum; z. B. ±6440 / ±6900 / 0..2200).
   - `ArenaConfig.useCustomBoostPads = true` mit denselben 34 Pads (6 groß, 28 klein) wie das Projekt, skaliert und in RS-Koordinaten; gemeinsame Quelle mit `BFSim` (BFConfig-Helfer), z. B. BF → RS: x = −Y, y = X, z = 70.
   - `MutatorConfig.goalBaseThresholdY = 5888 + 4.25 = 5892.25` (alt 5124.25); mit Ballmasse-`SetMutatorConfig` in einem Aufruf kombinieren.
   - `GetEffectiveMutatorConfig`-Diagnose/loggt die neuen Werte; `RLConst::ARENA_HEIGHT` bleibt 2048 = `FieldHeight`.
4. **BFSim:** `KickoffPosition`-Tabelle (alle 5 Slots × 1,15), die 34 Pad-Positionen (6 große + 28 kleine) aus der gemeinsamen BFConfig-Quelle für Legacy und als Vorlage für RS-Custom-Pads, Trainingsball-Positionen und sonstige feste Feldpositionen prüfen/skalieren. `SyncPadsFromPhysics` (Zuordnung über Koordinaten, Toleranz 5 uu) muss mit den Custom-Pads zusammenpassen. Bots nutzen `FieldHalfLength` bereits.
5. **BFArena (Sicht):** Markierungen, Mittelkreis/Mittellinie, Streifen, Seiten-/Stirnwände, runde Ecken, Tore, Rampen und Torraumkappen über die neuen Konstanten; Pad-Visuals kommen aus `Sim.Pads`. Alte hartkodierte Feldmaße (5120/4096/2944/1024/512 usw.) suchen und nur dort ersetzen, wo sie Feldgeometrie betreffen.
6. **Kamera (`BFCameraRig`/`BFCameraPawn`):** nutzt BFConfig-Felder und den neuen Eckradius (InsideArena/InsideGoal passen sich an). Tests auf neue Maße umstellen: Wandtest an neuer Wand (Y = FieldHalfWidth − 17 statt 4079, ggf. X-Bereich), Torfälle bleiben dynamisch, `BallCamFraming`-Rastergrenzen/Trefferzahl neu bestimmen. `.ai\plan\p11\kamera_regel.js` ist nur Referenz.
7. **Tests:** `Arena.Dimensions` auf neue Sollwerte; `RocketSim.MeshExport` (Dreiecke/Punkte gleich, Grenzen skaliert); `RocketSim.MeshCollision`; Tor-Erkennung an der neuen Torlinie (Ball jenseits 5892,25 in RS-Y löst Tor aus); Anstoßpositionen 1v1–4v4 auf neuen Maßen; Boost-Pads: 34 vorhanden, Positionen skaliert, Aufnahme erhöht Boost; Legacy-Wand/`CornerSum`-Tests anpassen. Legacy-31-Messwerte nur ändern, wo sie nachweislich von Arena-Maßen abhängen (dokumentieren); RocketSim-Flug-/Ball-Referenztests und physikalische Kernwerte (650 uu/s², 2300 uu/s, Rückprall 0,6 …) bleiben unverändert. `tools\physiktest.ps1`-Testliste aktualisieren.

**Abnahme:** Build Succeeded; `physiktest.ps1` PASS (alle Tests; 31 Messwerte mit Abweichungen begründet); `nettest.ps1` PASS; Autoshot Exit 0. Sicht/Fahrtest: Feld 117,8 × 94,2 m, Tor an neuer Linie, Boostfelder skaliert, runde Ecken intakt, Anstoß korrekt, Kamera an neuer Wand/neuem Tor unverändert gut. Sichtprüfung nach Entladen von Muse-Glimmer durch die Leitung/Nutzer.

---

## P11-7 Nachträge 26.12.2026: Arenadach +15 %, Trägheit der Dach-Hitbox, BallHitScale
**Nutzer (nach Vergleichslauf `-bf.HitboxMode=0`):** „ball ist noch zu schwer, das autodach hat keine richtige hitbox. und das Arenadach sollte etwas höher sein inkl richtiger Hitbox“; auf Nachfrage: Arenadach **+15 %**, „nur die Höhe bitte!“ (horizontal bleibt alles wie in P11-6). Entscheidung: Deckenhöhe 2355,2 uu (2048×1,15), **Torhöhe bleibt 642,775 uu**, horizontale Maße unverändert.

**Bereits von der Leitung erledigt (26.12.):** RocketSim `src/RLConst.h` lokal `ARENA_HEIGHT = 2048.f * 1.15f` (P11-7; Patches `ARENA_EXTENT_X/Y` + `ARENA_HEIGHT`), Bibliothek neu gebaut und nach `Source/ThirdParty/RocketSim` übernommen; Patch `Source/ThirdParty/RocketSim/patches/P11-6_RLConst_arenascale.patch` aktualisiert; `tools/build_rocketsim.ps1` prüft zusätzlich `ARENA_HEIGHT = 2048.f * 1.15f`; README ergänzt.

**Auftrag (ein Paket, Code + Tests; kein ThirdParty-Umbau):**
1. **Arenadach (Sicht/Kollision):** BFConfig `FieldHeight` = 2048×1,15 = **2355,2 uu** (z. B. `ArenaVerticalScale = 1.15f`; horizontale Konstanten NICHT ändern). BFArena/BFArenaGeometry nutzen `FieldHeight` für Wände, Ecken, Wand-Decke-Rampen, Dachträger, Tribünen, Kamera-Arenagrenzen; prüfen, dass Himmel (Z 3400), Dachträger (`FieldHeight+30/+90`) und Tribünen nicht kollidieren/abgeschnitten werden. **Mesh-Cache:** Kollisionsmesh erhält neuen Dateinamen (z. B. `bf_arena_soccar_s115_h115.cmf`) in Export/Init/BFRocketSim `ActiveMeshFileName`; beim Staging (`BFRocketSim::Init`) alte `.cmf`-Dateien im Staging-Ordner `meshes\active\soccar` VOR dem Kopieren löschen, damit RocketSim nur das aktuelle Mesh lädt. Erwartete Werte: Mesh 3592 Dreiecke / 1912 Punkte, Z-Obergrenze 2355,2; RocketSim-Deckenebene kommt aus gepatchtem `ARENA_HEIGHT`.
2. **Auto-Dach-Hitbox + Trägheit:** `-bf.HitboxMode` Standard bleibt **1** (Dach abgedeckt; aktueller Vergleichslauf war nur explizit `-bf.HitboxMode=0`). Damit das Auto nicht behäbig bleibt, in `BFRocketSim::AddOctaneCar` bei Modus 1 nach `AddCar` die Bullet-Drehträgheit des Autos auf die **Octane-Trägheit** setzen (Masse `RLConst::CAR_MASS_BT` = 180 bleibt; Hitbox-Kollisionsform bleibt 209×116,6×57,1). Rechenweg wie `Car.cpp`: halbe Ausdehnungen `CAR_CONFIG_OCTANE.hitboxSize * UU_TO_BT * 0.5f`; `Ixx = m/3*(hy²+hz²)`, `Iyy = m/3*(hx²+hz²)`, `Izz = m/3*(hx²+hy²)`; `Car->_rigidBody.setMassProps(CAR_MASS_BT, btVector3(Ixx,Iyy,Izz)); Car->_rigidBody.updateInertiaTensor();` (Referenz Octane `getInvInertiaDiagLocal()` ≈ (0,018564, 0,010434, 0,007582)). Bewusste Abweichung (größere Hitbox, Octane-Trägheit), in Kommentar/Plan dokumentieren.
3. **Ball weniger schwer (P11-4):** Schalter `-bf.BallHitScale=<0.3..1.5>`, Default 1.0 (RL), NaN/ungültig → 1.0, Parser wie SteerScale (URL-Form `-bf .BallHitScale=…`, nackter Name). Global in `BFPhysics` (`G_BFBallHitScale`, Get/Set, Clamp), zentral in `ABFGameMode::BeginPlay` parsen/setzen + loggen `bf.BallHitScale=…`; `FBFPhysicsRocketSim::Init` ruft `BFRS::SetBallHitScale` vor `CreateArena`. In `BFRS::CreateArena` `MutatorConfig.ballHitExtraForceScale` zusammen mit `ballMass`, `gravity`, `goalBaseThresholdY` in EINEM `Get/SetMutatorConfig` setzen (immer, da Torlinie gesetzt wird). `FBFRSMutatorConfig` + Diagnose-Log um `BallHitExtraForceScale` erweitern. Keine Änderung an Schwerkraft/Masse/Rückprall; 1.0 bleibt bytegleich.
4. **Tests:** `Adapter.BallHitScale` (Parser/Clamp/Default; effektiver Wert 1.0; 0.8 senkt Balltempo bei 1400 uu/s um ca. 9 ± 2 %; **1.3 erhöht um ca. 13 ± 2 %**, Winkel ~gleich; Reset auf 1.0). `Adapter.HitboxMode` erweitern: invInertiaDiag Modus 1 == Modus 0 (±1 %), zentraler Balltreffer: Auto-|angVel| Modus 1 ≈ Modus 0 (vorher 0,89 vs 0,07 rad/s), Flips landen auf Rädern (Höhen protokollieren, mit Trägheitskorrektur ggf. anders als 226/250/157), Rampe ok. Arenadach-Tests: `Arena.Dimensions` Höhe 2355,2; `RocketSim.MeshExport` Z-Grenze; `MeshCollision`/neuer Decken-Test (Ball nach oben gegen Decke: max Z ≈ 2355,2 − 93,15 = 2262,05 ±30; kein Durchtritt); Kamera-Tests (`WallCamera`/`GoalCamera` Deckenfälle mit `FieldHeight` statt 2007; `BallCamFraming` ggf. Z-Bereich/Erwartungen), `BFArenaGeometryTests`. `tools\physiktest.ps1` `$Expected`/Kommentar aktualisieren (73 → 75 falls 2 neue Tests). 31 Legacy-Messwerte unverändert; Octane-Referenztests Modus 0.
5. **Pflichtprüfung:** Build, `tools\physiktest.ps1` PASS, `tools\nettest.ps1` PASS, Headless-Smoke `-autotrain -nullrhi` (Default: bf.HitboxMode=1, bf.BallHitScale=1.0, keine Fatal; optional `-bf.BallHitScale=1.3`). Kein grafisches UnrealEditor (Muse-Glimmer geladen). Danach Gegenprüfung `tester`+`reviewer` durch die Leitung.
**Fahrtest-Reihenfolge:** erst Standardlauf (Dach 2355 mitsamt Kollision, Dach-Hitbox + Octane-Trägheit, BallHitScale 1.0) → Dach/Trägheit prüfen; danach separater Lauf mit `-bf.BallHitScale=1.3` → Ballgefühl.

---

## Fahrteststart (nach `strata launch --stop`)
```powershell
$ue  = 'C:\Users\manue\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe'
$prj = 'C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\Blechfussball.uproject'
& $ue $prj -game -physics=rocketsim "-bf.BallMassScale=1.0" "-bf.SteerScale=1.0"
```
60 FPS gelten automatisch. Ohne Begrenzung: `"-bf.MaxFPS=0"`.

## Status
| Paket | Status | Nachweis |
|---|---|---|
| P11-1 Ballkamera | **umgesetzt inkl. Wand-/Decken- und Torfix, Fahrtest offen** | 25.12.2026 developer: `BFCameraRig.h`, Tests `Camera.BallCamFraming` + `Camera.WallCamera`; Build Succeeded; `physiktest.ps1` 69/69, 31 Messwerte; `nettest.ps1` PASS; Raster Auto 99,18 %, beide 91,53 %; Wand/Decke: Position innen, Abstand 324,8–717,4, Auto-Winkel 22,4–24,4°; Torfix: Torraeume (bis X 6000, |Y|<=892,8, Z<=642,8, Rand 20) als Kamerabereich, Blickklemmung um das Auto-Zentrum (nicht Fokus +20); Test `Camera.GoalCamera` (720 Faelle + Zufahrt), `physiktest.ps1` 70/70, Raster Auto 100,00 %, beide 91,89 %. Autoshot Exit 0. Wandfix: weiche Fahrzeug-Hochachse U, Fokus geklemmt, kein Abstand 0/außerhalb |
| P11-2 Drehpunkt | **umgesetzt, Fahrtest offen** | 25.12.2026 developer: `CarVisualOffset (13,876,0,23,69)`, Actor = SimPos + Rot·Versatz (Modus 1) / bisher (Modus 0), `-bf.CarPivot=0|1` Standard 1, Kamera folgt `SimPos+(0,0,23,69)` Welt-oben, Debug-Hitbox direkt; Build Succeeded, `physiktest.ps1` 70/70, 31 Messwerte, `nettest.ps1` PASS; Unterkante Boden/Wand/Decke/Flip ±1 uu (Test); Autoshot mit `-bf.ShowHitbox=1` Exit 0 |
| P11-3 Auto +10 % inkl. Hitbox | **umgesetzt + Gegenprüfung bestanden, Fahrtest offen** | 26.12.2026 developer: Visual ×1,1 (209×116,6×89,5), `CarVisualCenterZ`/Orbit 27,76; Hitbox Modus 1 Standard 209×116,6×57,1 Offset 13,876/0/43,95, `-bf.HitboxMode=0` Octane; Debug-Box modusabhängig; Test `Adapter.HitboxMode`. Build Succeeded, 73/73 Tests, 31 Messwerte, nettest PASS, Smoke Default/0 PASS; Autoshot +ShowHitbox Exit 0. tester bestätigt; reviewer: kein Codefehler, Folgen: Flips ~doppelt so hoch (123→227/112→250/75→157 uu), Trägheit wächst mit Hitbox (Masse 180); Ballkontakt 54,6 uu früher. Offene niedrige Punkte: Client-Debug-Hitbox folgt Host-Modus nicht, Testisolation BFRS-Modus, Literale doppelt, alte Kommentare, Messwertanzahl-Prüfung |
| P11-7 Nachtrag | **umgesetzt + Gegenprüfung bestanden, Fahrtest offen** | 26.12.2026: Arenadach 2355,2 uu (RocketSim ARENA_HEIGHT gepatcht/Lib neu, Mesh s115_h115, Staging sauber, Decken-Test 2271,6); Trägheit Mode 1 = Octane (±0,4 %), Flips 230,0/209,5/127,6; `-bf.BallHitScale` (Default 1.0; Hecktreffer 1.3=756,3 vs 1.0=508,9); Build Succeeded, 74/74 Tests, 31 Messwerte, nettest PASS, Smoke Default/1.3 PASS; tester bestätigt; reviewer keine funktionale Regression, F1: zentraler Balltreffer Auto-|angVel| 4,28 vs 0,96 rad/s (Dachkante, Fahrtest beachten) + niedrige offene Punkte |
| P11-4 Ball | offen | |
| P11-5 Lenken/Springen/Flip | **Code umgesetzt + geprüft; Fahrtests offen (nach P11-7)** | 26.12.2026 developer: GravityScale 0.8–1.5 (Default 1.0), Test `Adapter.GravityScale`; tester: 71/71, 31 Messwerte, nettest PASS, 1.15-Smoke; reviewer: keine Regression. Werte 1.15: Sprung kurz 62,9, lang 183,5 uu, Vollgas unverändert, Ballfall 1,567 s |
| P11-6 Arena 15 % | **umgesetzt, Fahrtest offen** | 26.12.2026 developer + Leitung: Faktor 1,15 horizontal (Feld 11776 × 9420,8, Tor 2053,3 × 1012, Eckenradius 1324,8, Höhe 2048/Tor 642,775); Kollisionsmesh `bf_arena_soccar_s115.cmf`, Staging `meshes\active`, RS Custom-Pads 34 + Bounds ±6440/±6900 + GoalBaseThresholdY 5892,25; Kickoff/Pads/Training/Bots/Kamera/Tests. **Nachträge:** Engine-DefaultPawn entfernt (dunkle Kugel); **Seitenwand:** RocketSim `ARENA_EXTENT_X/Y` lokal 1,15× gepatcht (Patch abgelegt, Build-Skript prüft), Lib neu gebaut, Test `RocketSim.SideWallExtent` (72/72; Fahrt erreicht Wand −4698, max Z 2034). tester 72/72 + nettest PASS + Smoke; reviewer ohne blockierende Befunde (Auflagen umgesetzt). Autoshot Exit 0. Fahrtest Wand/Rampe/Arena offen |

Messprogramm: `.ai\plan\p11\rocketsim_messung.cpp` (gegen `_analysis\rocketsim_spike` gebaut, eigenes Arena-Mesh).
