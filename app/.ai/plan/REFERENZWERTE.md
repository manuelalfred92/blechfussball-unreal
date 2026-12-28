# Referenzwerte

Einheiten: 1 uu = 1 cm. Koordinaten dieser Tabelle: wie RLBot/RocketSim (X = Breite, Y = Längsachse).
Für Unreal drehen: `BF.X = RS.Y`, `BF.Y = -RS.X`.

Quellen (abgerufen am 24.12.2026; R am 28.12.2026):
- **W** = RLBot-Wiki, https://wiki.rlbot.org/v4/botmaking/useful-game-values/ (Abschnitt Basic Dimensions: „Corner wall length: 1629.174“, „corner planes intersect the axes at ±8064 at a 45 degree angle“, „curvature at the intersections is ignored“)
- **S** = RocketSim `src/RLConst.h` und `src/Sim/Car/CarConfig/CarConfig.cpp`, Commit `c2baacb8`
- **R** = rlrml/subtr-actor `src/domain/arena_geometry.rs` (Community-Messung aus Aufzeichnungen bzw. RL-Kollisionsmesh; `STANDARD_ARENA_CORNER_CUT` 1152, `STANDARD_ARENA_WALL_JOINT_RADIUS` 900 („fitted to recorded wall rides“, Kollisionsmesh innerhalb 30 uu), `STANDARD_ARENA_FLOOR_RAMP_RADIUS` 256, `STANDARD_ARENA_CEILING_RAMP_RADIUS` 512), https://raw.githubusercontent.com/rlrml/subtr-actor/master/src/domain/arena_geometry.rs

## Arena
| Größe | Wert | Quelle |
|---|---|---|
| Seitenwände | X = ±4096 | W, S |
| Stirnwände | Y = ±5120 | W, S |
| Decke | 2048 (Code bisher 2044) | W, S |
| Eckebenen | 45°, \|X\|+\|Y\| = 8064; Eckwand 1629,174 = 1152·√2 lang (Krümmung an den Enden in der Länge ignoriert) | W |
| Eck-Übergangsrundung (Seitenwand → Eckebene → Stirnwand) | Radius ca. 900 an beiden Enden (Kollisionsmesh innerhalb 30 uu) | R |
| Rampe Boden–Wand | Radius ca. 256, in RL nicht kreisförmig | W |
| Rampe Wand–Decke | Radius 512 | R |
| Tor: halbe Breite / Höhe / Tiefe (Öffnung) | 892,755 / 642,775 / 880 | W |
| Torraum-Innenecken (eigene Modellierung, nicht vermessen) | Radius 130 | – |
| Torlinie in RocketSim | Rinne bei 5124,25, wirksam ab Ballmitte 5215,5 (= 5124,25 + 91,25) | S |
| Wand-Reibung / -Rückprall | 0,6 / 0,3 | S |

## Ball
| Größe | Wert | Quelle |
|---|---|---|
| Radius / Ruhehöhe | 91,25 / 93,15 | W, S |
| Masse (Auto = 180) | 30 | W, S |
| Rückprall / Reibung | 0,6 / 0,35 | W, S |
| Luftwiderstand | 0,03 | S (W: 0,030562) |
| Höchsttempo / Drehrate | 6000 / 6 rad/s | W, S |
| Gravitation | 650 nach unten | W, S |

Die Kartenpakete der lokalen Analyse nennen −550; welcher Wert im Spiel wirkt, war dort nicht entscheidbar. Es gilt 650.

**P14 (28.12.2026):** Blechfussball setzt die Arena-Form danach um: Ecken 45°-Ebenen mit Übergangsradius 900 (CornerJointRadius), Toröffnung in Kollision und Rahmen = 892,755 × 642,775 (der frühere 10-uu-Rahmenzug lag innen), Wand–Decke-Rampe Radius 512. Die Eck-Übergangsradien sind eine Messnäherung (R), kein exakter zugesicherter RL-Wert; der gerade Teil der Eckebene ist damit 1152·√2 − 2·900·tan(22,5°) = 883,6 uu lang.

## Auto (Octane)
| Größe | Wert | Quelle |
|---|---|---|
| Hitbox L × B × H | 120,507 × 86,699 × 38,659 (oft zitiert: 118 × 84 × 36) | S |
| Hitbox-Versatz vor / hoch | 13,876 / 20,755 | S |
| Ruhehöhe Ursprung | 17,01 | W |
| Rad vorn: Radius, Position | 12,5 bei (51,25; ±25,9) | S |
| Rad hinten: Radius, Position | 15 bei (−33,75; ±29,5) | S |
| Höchsttempo Gas / Boost / Supersonic | 1410 / 2300 / 2200 (halten ab 2100 für 1 s) | W, S |
| Bremsen / Ausrollen | 3500 / 525 | W |
| Gas in der Luft | 66,667 | W, S |
| Boost Boden / Luft / Verbrauch | 991,667 / 1058,333 / 33,3 je s | W, S |
| Sprung: Impuls / Halten / max. Haltezeit | 291,667 / 1458,333 / 0,2 s | S |
| Doppelsprung-Fenster | 1,25 s | S |
| Flip: Impuls / Drehzeit / Moment X, Y | 500 / 0,65 s / 260, 224 | S |
| Luftmoment (P, Y, R) / Dämpfung | (130, 95, 400) / (30, 20, 50) | S |
| Höchste Drehrate | 5,5 rad/s | W, S |

## Auto–Ball und Auto–Auto
| Größe | Wert | Quelle |
|---|---|---|
| Stoß Auto–Ball: Reibung / Rückprall | 2,0 / 0,0, plus Zusatzimpuls | S |
| Zusatzimpuls-Faktor über Relativtempo | (0; 0,65) (500; 0,65) (2300; 0,55) (4600; 0,30) | S |
| Zusatzimpuls Z / vorwärts / max. Δv | 0,35 / 0,65 / 4600 | S |
| Bump-Sperre / Wiederkehr nach Demolition | 0,25 s / 3 s | S |

## Pads und Start
| Größe | Wert | Quelle |
|---|---|---|
| Groß: Radius / Höhe / Menge / Abklingzeit | 208 / 168 / 100 / 10 s | W |
| Klein: Radius / Höhe / Menge / Abklingzeit | 144 / 165 / 12 / 4 s | W |
| Start-Boost | 33,3 | S |
| Anstoß Blau (Orange gespiegelt) | (±2048; −2560), (±256; −3840), (0; −4608) | W, S |
| Respawn Blau | (±2304; −4608), (±2688; −4608) | W, S |

Die 34 Pad-Positionen stimmen laut Stichprobe mit dem vorhandenen Code überein; vollständige Liste in W.
