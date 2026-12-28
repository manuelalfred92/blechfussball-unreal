# G3 Gate - Arena-Optik (Stadionmoebel: Tornetz, Flutlicht)

- Datum: 2026-12-28
- Ergebnis: umgesetzt und technisch geprueft; **Sichtabnahme durch den Nutzer offen**
- Hinweis: FPS indikativ (STRATA aktiv, Modell nicht entladen); Physik/Protokoll unveraendert.

## Umsetzung

- **Tornetz-Mesh:** `tools\art\gen_goal_net.py` v2 auf die Arena-Masse (P11-6 x1,15: `GoalHalfWidth` 1026,66825, `GoalHeight` 642,775, `GoalDepth` 1012). Die Panel-Ebenen sind um `BULGE = 30` nach innen gerueckt und woelben sich nach aussen bis genau an die Torraum-Grenzen; Raster 50 cm (nur fuer die Woelbung), UV = Rasterzelle (i, j). Ausgabe `tools\art\out\bf_goal_net.obj`: 1.940 Punkte, 3.520 Dreiecke; `tools\art\verify_goal_net.py` alle Checks OK (bbox X 0..1012, Y +-1026,668, Z 0..642,775). Eingebettete Fallback-Kopie `Source\Blechfussball\BFGoalNetData.h` (`tools\ue\gen_goal_net_embedded.ps1`).
- **Material `M_BFNet`** (`tools\ue\import_g3_net.py` → `/Game/Arena/Materials/M_BFNet`): BLEND_MASKED, TwoSided, DefaultLit; BaseColor = Color (0,80/0,82/0,85), Roughness 0,55, Specular 0,35. OpacityMask prozedural ohne Textur: TexCoord × Tiles (4,0) → Frac → |x−0,5| je Kanal → Max → `saturate((m − (0,5 − Thread)) × Sharpness)` mit Thread 0,06, Sharpness 60 → Faden an den Zellraendern, Loch in der Zelle (≈ 12,5-cm-Maschen).
- **`BFArena.cpp`:**
  - `CreateGoalNetActor()` (OBJ-Lader mit `v/vt`, ProceduralMesh-Sektion, Normale aus Flaechen): je Tor ein Actor `BFArenaGoalNetMeshP` (+X) / `BFArenaGoalNetMeshM` (−X, 180° gedreht), Ursprung Torlinienmitte am Boden; NoCollision, CastShadow aus; wird nach dem Rampen-Aufraeumen erzeugt (kein Namenskonflikt bei mehrfachem `Build()`). Log `G3: Tornetz BFArenaGoalNetMeshM/P geladen aus ...\bf_goal_net.obj: 3520 Dreiecke, 1940 Punkte`.
  - Die alten Balken-Netzlinien entfallen, bleiben nur als Fallback aktiv, wenn `M_BFNet` fehlt.
  - **Flutlicht-Baenke:** 4 sichtbare Lampenbaenke an den Arenaecken ueber den 4 Punktlichtern (`(±4700, ±3650, 2280)`): dunkles Metallgehaeuse (110×560×270), 6 leuchtende Lampenfelder (Glow, HDR 4,2/4,3/4,5), zur Feldmitte `(0,0,250)` geneigt; Engine-Boxen, NoCollision, CastShadow aus (reine Optik).
- **Tribuenen:** unveraendert aus G1b (4 Stufen je Seite, Sitzbloecke, Zuschauerpunkte hinter Glas).
- Keine Aenderung an Physik, Protokoll, Hitbox, Sicht-Skalen oder Kollisionsgeometrie.

## Messung vorher/nachher

| | Log | FPSAVG | Bilder |
|---|---|---|---|
| vorher | G2-Autoshot (28.12.2026) | 135,17 | `.ai\grafik\G3_before_kickoff.png`, `G3_before_drive.png` (Kopien von `G2_after_*`) |
| nachher | `.ai\grafik\G3_autoshot.log` | 142,66 | `.ai\grafik\G3_after_kickoff.png`, `G3_after_drive.png`, `G3_goal_crop.png` |

Autoshot Exit 0. Erster Lauf noch mit „Preparing Shaders (1)" (neues Material `M_BFNet`, Himmel/Kickoff-Bild unvollstaendig), zweiter Lauf sauber (142,66 FPS, +7,5 gegenueber G2-Messung – im Rauschen/Systemlast). Sicht: Flutlicht-Baenke an den Dachecken mit weissen Lampenfeldern im dunklen Gehaeuse; im Tor feines helles Netz vor der teamfarbenen Torraum-Wand (`G3_goal_crop.png`).

## Pruefungen

- `tools\art\verify_goal_net.py`: alle Checks OK (bbox, Dreiecke 3520, vt je v, Woelbung bis Torraum-Grenze)
- `tools\art\assetgate.ps1`: ASSETGATE OK (Exit 0)
- `tools\physiktest.ps1`: Build Succeeded, **78/78 Tests**, 31 Messwerte unveraendert, PHYSIKTEST PASS
- `tools\nettest.ps1 -Port 7778`: NETTEST PASS (inkl. 3D-Nachweis, Ablehnungsgrund)
- Headless-Smoke `-game -autotrain -nullrhi -nosound`: Exit 0, Log `G3: Tornetz BFArenaGoalNetMeshM/P geladen ... 3520 Dreiecke, 1940 Punkte`, keine Fatal/Assert

## Offen

- Sichtabnahme des Nutzers (Netz-Optik, Flutlicht-Baenke, Groesse/Position); moegliche Feinjustierung: Fadendicke (`Thread`), `Tiles`, Bankgroesse/-position.
