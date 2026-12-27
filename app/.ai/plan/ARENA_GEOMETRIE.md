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
| `Corners` | 45°-Ebenen mit \|X\| + \|Y\| = 8064 |
| `FloorWallRamps` | Viertelkreis-Rampen (8 Segmente) inkl. Eck-Patches, an der Toröffnung End-Kappen |
| `WallCeilingRamps` | Viertelkreis-Rampen (8 Segmente) inkl. Eck-Patches |
| `Goals` | Tor-Rückwände (±6000), Torseiten, Tordecken |

Alle Dreiecksnormalen zeigen ins Spielfeld (Referenzpunkt (0, 0, 300)).
Benachbarte Abschnitte teilen sich exakt dieselben Kantenpunkte;
die Tests prüfen, dass jede (auf 1 uu quantisierte) Kante genau zweimal
vorkommt (1116 unique Kanten, 0 fehlerhaft).

## Parameter
- Boden–Wand-Rampe: Radius **256** (ca. 256; in RL nicht kreisförmig,
  hier segmentierte Viertelkreis-Näherung), 8 Segmente.
- Wand–Decke-Rampe: Radius **256, UNGEPRÜFT** – keine Quelle in
  `REFERENZWERTE.md`; als benannter Parameter `WallCeilingRampRadius`
  in `BFArenaGeometry.h` geführt. Bei neuer Messung nur dort ändern.
- Decke: **2048** (`BFConfig::FieldHeight`, von 2044 korrigiert).
- Tor: halbe Breite 892,755, Höhe 642,775, Tiefe 880 (±5120 → ±6000).

## Sichtbild
`BFArena::Build()` erzeugt die Wandfuß-Rampen nicht mehr als
45°-Boxen, sondern als `UProceduralMeshComponent` aus
`FloorWallRamps` (`bCollision = false` / `NoCollision`, alte
`BFArenaRampMesh`-Aktoren werden vor dem Neuaufbau entfernt).
Die übrigen Arena-Objekte bleiben unverändert.

## Offen / für P5
- RocketSim-Export: die Abschnitte sind getrennt; P5 exportiert die
  dort nötigen Teile (Boden, Decke, X-Wände liefert RocketSim selbst
  als Ebenen). Keine Duplikate im Export erzeugen.
- Wand–Decke-Radius prüfen, sobald eine Quelle vorliegt.
