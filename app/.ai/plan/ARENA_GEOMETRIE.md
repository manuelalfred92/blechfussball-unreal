# Arena-Geometrie (P3)

Eine Quelle für Kollision und Sichtbild: `BFArenaGeometry::Build()`
(`Source\Blechfussball\BFArenaGeometry.h/.cpp`, rein, ohne Welt).
Koordinaten: X = Länge (Tore bei ±5120), Y = Breite (±4096), Z = Höhe.
Quellen der Maße: `REFERENZWERTE.md` (Arena).

## Abschnitte (`FBFMeshSet`)
| Abschnitt | Inhalt |
|---|---|
| `Floor` | Fächer vom Ursprung über den eingeschnittenen Grundriss-Achtpunkt inkl. Tor-Ausläufe bis X = ±6000 |
| `Ceiling` | Fächer von (0, 0, 2048) über den eingeschnittenen Achtpunkt |
| `SideWalls` | Y = ±4096, bei Torhöhe (642,775) gesplittet |
| `EndWalls` | X = ±5120 mit Toröffnung \|Y\| < 892,755, Z < 642,775 |
| `Corners` | P14: 45°-Ebenen mit \|X\| + \|Y\| = 8064 plus je Ecke zwei Übergangsbögen (Radius 900, 8 Segmente je 45°-Bogen, 17 Kanten je Ecke) |
| `FloorWallRamps` | Viertelkreis-Rampen (8 Segmente) inkl. Eck-Patches, an der Toröffnung End-Anfasung (`GoalRampTaper 384`) |
| `WallCeilingRamps` | Viertelkreis-Rampen (8 Segmente, Radius 512) inkl. Eck-Patches |
| `Goals` | Tor-Rückwände (±6000), Torseiten, Tordecken; Tunnel-Innenmaße = Tormund (892,755 / 642,775), Eckenradius 130 |

Alle Dreiecksnormalen zeigen ins Spielfeld (Referenzpunkt (0, 0, 300)).
Benachbarte Abschnitte teilen sich exakt dieselben Kantenpunkte;
die Tests prüfen, dass jede (auf 1 uu quantisierte) Kante genau zweimal
vorkommt (1116 unique Kanten, 0 fehlerhaft).

## Parameter
- Boden–Wand-Rampe: Radius **256** (ca. 256; in RL nicht kreisförmig,
  hier segmentierte Viertelkreis-Näherung), 8 Segmente.
- Wand–Decke-Rampe: Radius **512** (P14; Quelle R in `REFERENZWERTE.md`,
  vorher 256 ungeprüft), 8 Segmente, Parameter `WallCeilingRampRadius`.
- Ecken (P14): 45°-Ebene |X|+|Y| = 8064 (Abschnitt `CornerCut` 1152 je Wand),
  Übergangsradius `CornerJointRadius` 900 an Seiten- und Stirnwand
  (Quelle R, Messnäherung). Gerade Wandenden: X = ±3595,208 (Seite),
  Y = ±2571,208 (Stirnwand); gerades Mittelstück der Eckebene 883,6 uu.
  `BFConfig::CornerTangentLength/SideWallTangentX/EndWallTangentY` liefern
  dieselben Werte für Kamera (`BFCameraRig::HorizontalWallFold`) und Sichtwände
  (`BFArenaGeometry::BuildWallOutline`).
- Decke: **2048** (`BFConfig::FieldHeight`, von 2044 korrigiert).
- Tor: Öffnung (Kollision und Rahmen) halbe Breite 892,755, Höhe 642,775,
  Tiefe 880 (±5120 → ±6000). Eigenmodellierter Rahmen: Band 90, Innenradius
  130, Pfostenfuß-Flare 130, Toe 60; `GoalFrameFootOuterY` 1112,755.

## Sichtbild
`BFArena::Build()` erzeugt die Wandfuß-Rampen nicht mehr als
45°-Boxen, sondern als `UProceduralMeshComponent` aus
`FloorWallRamps` (`bCollision = false` / `NoCollision`, alte
`BFArenaRampMesh`-Aktoren werden vor dem Neuaufbau entfernt).
Die Eckwände (Bögen + 45°-Ebene) sind Boxen entlang
`BFArenaGeometry::BuildWallOutline()` (P14), Torrahmen und Torraum
nutzen die glatten Toröffnungs-Maße.
Die übrigen Arena-Objekte bleiben unverändert.

## Offen / für P5
- RocketSim-Export: die Abschnitte sind getrennt; P5 exportiert die
  dort nötigen Teile (Boden, Decke, X-Wände liefert RocketSim selbst
  als Ebenen). Keine Duplikate im Export erzeugen. P14-Exportzahlen:
  6804 Dreiecke / 3622 Punkte; Datei `bf_arena_soccar_s100_h100_p14.cmf`.
- Wand–Decke-Radius: mit Quelle R (512) gesetzt; nur die
  Kollisionsmesh-Näherung des RL-Werts ist belegt, nicht exakt vermessen.
