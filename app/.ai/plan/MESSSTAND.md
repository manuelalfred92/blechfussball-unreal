# P1 – Physik-Messstand: Ergebnis (Ist-Werte der Ausgangslage)

Stand: 24.12.2026. Gemessen mit den Automation-Tests in
`Source\Blechfussball\Tests\BFPhysicsTests.cpp` (`Blechfussball.Physics.*`),
die `FBFSim` direkt durchrechnen (keine Welt, `Step(1/120, …)`).
Runner: `tools\physiktest.ps1` (Build + headless Automation-Lauf).
Ergebnis des Laufs: **Build `Succeeded`, 9/9 Tests `Success`, 31 Messwerte**
in `Saved\PhysicsTests\messwerte.txt` (Log: `Saved\PhysicsTests\automation.log`).

Die Tests schlagen wegen Abweichungen **nicht** fehl – sie messen die
Ausgangslage. Physik wurde in diesem Paket nicht geändert.

Aufruf (Execution-Policy auf dem Rechner ist `Restricted`, daher Bypass für
diesen einen Aufruf):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "tools\physiktest.ps1"
```

## Messungen a–h (+ i)

| Messung | Ist | Soll | Abweichung | Befund 1–5 |
|---|---|---|---|---|
| a) Beschleunigung, Tempo nach 1 s (Gas, ohne Boost) | 1001.88 uu/s | 1410.00 uu/s (MaxSpeed) | −408.12 | – |
| a) Beschleunigung, Tempo nach 5 s | 1410.00 uu/s | 1410.00 uu/s | 0.00 | – |
| a) Beschleunigung, Zeit bis 1000 uu/s | 1.000 s | kein Referenzwert | – | – |
| a) Beschleunigung, Zeit bis MaxSpeed | 2.633 s | kein Referenzwert | – | – |
| b) Boost-Höchsttempo, Peak (5 s, Vorrat voll geladen) | 2300.00 uu/s | 2300.00 uu/s (BoostMaxSpeed) | 0.00 | – |
| b) Boost-Tempo nach 5 s | 2300.00 uu/s | 2300.00 uu/s | 0.00 | – |
| b) Boost-Vorrat nach 5 s | 13.83 | 0 (Erwartung des Tests) | +13.83 | – |
| c) Sprung kurz, Maxhöhe | 95.82 uu | 65.44 uu (Impuls² / 2·g) | +30.38 | 3: bestätigt (s. u.) |
| c) Sprung gehalten (0,24 s), Maxhöhe | 95.82 uu | 65.44 uu | +30.38 | 3: bestätigt |
| c) Halten-Differenz (gehalten − kurz) | 0.00 uu | 0.00 uu | 0.00 | **3: bestätigt** |
| c) Doppelsprung, Gesamt-Maxhöhe | 249.60 uu | 65.44 uu (Einzeltheorie) | +184.17 | – (Doppelsprung wirkt) |
| c) Doppelsprung, zusätzlich gegen kurz | +153.78 uu | – | – | – |
| c) Doppelsprung, Höhe vor Doppelsprung | 66.01 uu | 65.44 uu | +0.57 | – |
| d) Ballfall, Vel.Z nach 0,5 s (Start Z=1000) | −322.58 uu/s | −325.00 uu/s | +2.42 | – |
| d) Ballfall, effektive Beschleunigung | 645.15 uu/s² | 650.00 uu/s² | −4.85 | – (Luftwiderstand) |
| e) Ballrückprung, Maxhöhe nach Fall aus 1000 uu | 306.22 uu | 327.15 uu (Fallhöhe · 0.6²) | −20.93 | – |
| e) Ballrückprung, Verhältnis | 0.34 | 0.36 (0.6²) | −0.02 | – |
| e) Ballrückprung, Erstkontakt erreicht | ja | ja | 0 | – |
| f) Flughöhe mit Boost (Sprung + 1 s Boost/Gas) | 95.82 uu | 65.44 uu | +30.38 | 2: bestätigt (s. u.) |
| f) Waagrechtes Tempo nach 1 s Boost | 1154.41 uu/s | 1058.33 uu/s (nur Δv des Boosts) | +96.08 | 2: bestätigt |
| f) PitchVis nach Boost | −0.11 rad | −0.90 rad (Test-Soll, nicht Referenz) | +0.79 | **1: bestätigt** |
| g) Wand-Sprung, Maxhöhe (1 uu von der Wand) | 2.43 uu | 65.44 uu | −63.01 | **4: bestätigt** (s. u.) |
| g) Wand-Sprung, Höhe nach 0,5 s | 2.43 uu | 0.00 uu | +2.43 | 4: bestätigt |
| g) Wand-Sprung, Pos.Z nach 1,0 s | 20.43 uu | 18.00 uu (CarRestOffset) | +2.43 | 4: bestätigt |
| g) Wand-Sprung, Grounded nach 1,0 s | 0 | 1 | −1.00 | 4: bestätigt |
| h) Ballkontakt, Min. Pos.Z (Ball fällt auf Auto) | 127.25 uu | 148.34 uu | −21.09 | **5: bestätigt** |
| h) Ballkontakt, End-Pos.Z nach 2 s | 219.56 uu | 148.34 uu | +71.22 | – (nach Stoß; Min. zählt) |
| i) Luftsteuerung, ΔYaw nach 0,5 s (Steer=1) | 77.13° | 91.67° (3,2 rad/s · 0,5 s) | −14.54 | **1: bestätigt** |
| i) Luftsteuerung, PitchVis nach 0,5 s | −0.32 rad | −0.90 rad (Test-Soll) | +0.58 | **1: bestätigt** |
| i) Luftsteuerung, RollVis nach 0,5 s | 1.20 rad | 1.20 rad (Clamp) | 0.00 | **1: bestätigt** |

Anmerkungen zu den Sollwerten: Die Beschleunigungs-Zeiten haben in
`REFERENZWERTE.md` keinen Referenzwert. `Flug_WaagerechtesTempo` und die
`PitchVis`-Sollwerte sind nur grobe Test-Ansätze (Δv bzw. Clamp), keine
Referenzwerte – die Befund-Bewertung stützt sich dort auf die Richtung
des Verhaltens, nicht auf die Zahl.

## Befunde 1–5: bestätigt / widerlegt

| Nr. | Befund | Urteil | Messbeleg / Ursache im Code |
|---|---|---|---|
| 1 | Auto dreht physikalisch nur um die Hochachse; Nicken/Rollen reine Optik | **Bestätigt** | `Forward()` nutzt nur `YawDeg` (Z = 0). Luftzweig: nur `YawDeg` wird physikalisch geändert (77,13° in 0,5 s); `PitchVis`/`RollVis` sind nur geklemmte Optik-Werte (−0,32 / 1,20 rad) und beeinflussen keine Geschwindigkeit. |
| 2 | Luft-Boost schiebt nur waagerecht, echtes Fliegen nicht möglich | **Bestätigt** | Luft-Boost: `Vel += Fwd * BoostAccelAir * Dt` mit `Fwd` ohne Z-Anteil. Nach 1 s Boost ist die Flughöhe (95,82 uu) exakt die Sprunghöhe ohne Boost; nur das waagrechte Tempo steigt (1154,41 uu/s). |
| 3 | Sprunghöhe nicht durch Halten steuerbar (`JumpHoldAccel` unbenutzt) | **Bestätigt** | Kurz = gehalten = 95,82 uu, Differenz 0,00 uu. `JumpHoldTimer` wird gesetzt, aber nirgends ausgelesen; `JumpHoldAccel` fehlt im Code. (Beide Höhen liegen über der reinen Theorie 65,44 uu, weil im 30-uu-Kontaktband `MinD <= 30` noch kein Luftzweig/Gravität greift – das ist Messstand-Nebenbefund, kein Halten-Effekt.) |
| 4 | Wandfahren geht nicht; senkrechte Geschwindigkeit nahe der Wand wird auf 0 gesetzt / Auto hängt in der Luft | **Bestätigt, mit Präzisierung** | Gemessen: Maxhöhe nur 2,43 uu statt 65,44 uu. Ursache: Die Wandnormale wird zur Kontakt­normale, der Sprung-Impuls wird entlang `Normal * JumpImpulse` nach innen statt senkrecht gegeben – es gibt keinen senkrechten Sprung. Präzisierung: Das Auto „hängt“ nicht auf Höhe, es bleibt praktisch am Boden (Pos.Z 20,43 uu nach 1 s, nicht mehr `Grounded`). |
| 5 | Hitbox ca. 20 uu zu tief und ohne Vorwärtsversatz | **Bestätigt** | Ballkontakt-Minimum 127,25 uu vs. 148,34 uu (−21,09 uu). `CarBallCollisions` nutzt einen auf `C.Pos` zentrierten Kasten (Halbe Höhe 38,659/2), ohne den Referenz-Versatz 20,755 hoch und 13,876 vor. Der Endwert nach 2 s (219,56 uu) ist ein bereits abgestossener Ball und kein Kontaktmaß. |

## Nicht in diesem Paket

Keine Physikänderung, kein Umbau von `FBFSim`, keine weiteren Pakete (P2+).
Der Boost-Vorrat nach 5 s (13,83 statt leer) und die Ball-Rückprallhöhe
unter der Theorie sind Ist-Werte des Messstands (Verbrauch bzw.
Luftwiderstand), keine Befund-Zusagen.
