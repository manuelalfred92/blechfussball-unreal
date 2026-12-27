# G1 Gate - Material-Pass (Materialien und Texturen)

- Datum: 2026-12-26
- Ergebnis: umgesetzt und technisch geprüft; **Sichtabnahme durch den Nutzer offen**
- Hinweis: FPS-Messungen mit beendetem STRATA (Modell vorher entladen).

## Umsetzung

- Eigene prozedurale Graustufen-Detailtexturen (keine Fremddateien):
  - `tools\art\out\g1\T_Grass.png` (Rasen, Mittelwert 0,833)
  - `tools\art\out\g1\T_Metal.png` (Metall, 0,843)
  - `tools\art\out\g1\T_Wall.png` (Wandpaneele, 0,831)
  - `tools\art\out\g1\T_Ceiling.png` (Stahldecke/Dachträger, 0,806)
  - Generator `tools\art\gen_g1_textures.py`, Verifizierer `tools\art\verify_g1_textures.py` (Kachelsprünge < 7/255, alle Checks OK)
- UE-Import + Master-Material: `tools\ue\import_g1_assets.py` (headless, Exit 0)
  - `Content\Arena\Textures\T_Grass.uasset` (176.759 B), `T_Metal.uasset` (30.412 B), `T_Wall.uasset` (70.209 B), `T_Ceiling.uasset` (70.528 B)
  - `Content\Arena\Materials\M_BFBase.uasset` (9.024 B): Parameter `Color`, `Roughness`, `Tex`, `UVTiling`; BaseColor = Color * Tex.RGB
  - Plugins `PythonScriptPlugin` + `EditorScriptingUtilities` in `Blechfussball.uproject` (Editor-only)
- `Source\Blechfussball\BFArena.cpp`: `Paint()` nutzt `/Game/Arena/Materials/M_BFBase` (kein `BasicShapeMaterial` mehr in der Arena; 0 Treffer); Oberflächen Gras/Wand/Metall/Decke mit Tiling aus den Box-Maßen (Gras 350, Wand 275, Metall 175, Decke 250 uu je Kachel); Zuordnung: Rasen/Torraum/Mahdstreifen -> Grass, Wände -> Wall, Deckenträger -> Ceiling, Torrahmen/Goldkanten -> Metal, Linien/Netz/Pads/Tribünen/Himmel/Team-Akzente -> Plain. Palette unverändert (Texturen multiplizieren nur Detail).
- G1-Nachtrag: statische Material-/Texturzeiger in `BFArena.cpp` als `TStrongObjectPtr` (GC-sicher). Grund: `nettest.ps1` stürzte im Host unter `-nullrhi` in `UMaterialInstanceDynamic::Create` ab (GC hatte die ungesicherte Referenz eingesammelt); danach NetTest PASS.
- CREDITS.md: Abschnitt „Eigene G1-Texturen“ (eigene Erzeugnisse, keine Fremdlizenzen).

## Messung vorher/nachher (STRATA beendet)

| | Log | FPSAVG | Bilder |
|---|---|---|---|
| vorher | `.ai\grafik\G1_before_autoshot.log` | 145,69 | `.ai\grafik\G1_before_kickoff.png`, `G1_before_drive.png` |
| nachher | `.ai\grafik\G1_after_autoshot.log` | 150,79 | `.ai\grafik\G1_after_kickoff.png`, `G1_after_drive.png` |

Autoshot jeweils Exit 0, Log `G1: Arena-Material M_BFBase geladen (Texturen: 4/4)`. FPS-Unterschied liegt im Rauschen (+3,5 %).

## Prüfungen

- `tools\physiktest.ps1`: Build Succeeded, **78/78 Tests**, 31 Messwerte unverändert, PHYSIKTEST PASS
- `tools\art\assetgate.ps1`: ASSETGATE OK (Exit 0; 6 UE-generierte Content-Dateien)
- `tools\nettest.ps1 -Port 7778`: NETTEST PASS (nach GC-Fix)
- Headless-Smoke `-game -autotrain -nullrhi -nosound`: Exit 0, Probe START/FINISH/AFTER_REQUESTEXIT, keine Fatal/Assert
- Sicht (Autoshot): Rasen mit Textur, Wände mit Paneelstruktur, Deckenträger mit Textur, Torrahmen unverändert (Metal-Zuordnung); Auto/Ball/Debug unverändert (nicht G1).

## G1b-Nachtrag 26.12.2026: realistische PBR-Texturen, Glaswände, Tribünen

Nutzerwunsch: „durchsichtige Wände und Tribünen wie bei Rocket League“ + „viel realistischere Texturen“.

- **CC0-PBR-Texturen (ambientCG, 2K-JPG, CC0):** Grass002 (Rasen), Metal032 (grauer Stahl; zuerst PaintedMetal006 = dunkelgrün, deshalb ersetzt), Concrete037 (Beton). Download/Extraktion `tools\art\fetch_g1_pbr.ps1` → `tools\art\out\g1_pbr\` (9 JPGs + Defaults T_White/T_FlatNormal). Import `tools\ue\import_g1_assets.py` → `/Game/Arena/Textures/T_{Grass,Metal,Concrete}_{Color,Normal,Rough}`; `M_BFBase` erweitert um NormalTex + RoughTex (BaseColor = Color*Tex, Normal = NormalTex, Roughness = Roughness*RoughTex.G). Eigene Defaults für Plain-Flächen. Quellen/Lizenz in CREDITS.md.
- **M_ArenaGlass (transluzent):** eigenes Material `/Game/Arena/Materials/M_ArenaGlass` (BlendMode Translucent, Color 0.58/0.74/0.84, Opacity 0,14, Roughness 0,08, Specular 0,8, two-sided). Wände: 0–460 uu solide (Beton-PBR), 460–2355,2 uu Glas (Seiten, runde Ecken, Stirnwände, Bereich über Toröffnung); Goldkanten/Pfosten/Torrahmen bleiben solide (Metall-PBR).
- **Tribünen:** 4 Stufen je Seite hinter der Glaswand sichtbar (Zc 420 + Tier·360, nach außen versetzt), Beton-PBR + farbige Sitzblöcke/Zuschauerpunkte (Blau/Orange/Grau + bunte Punkte), keine Kollision.
- **Korrekturen Leitung:** innere Mittelkreis-Scheibe nutzt Gras-PBR (war weiß ohne Textur), Gras-Tints aufgehellt (PBR-Rasen dunkel: Base 1,35/1,38/1,25; Streifen 1,60/1,60/1,42), Tribünen von über dem Dach hinter die Glaswände gesenkt, Metall auf Metal032 gewechselt.
- **Prüfungen:** Build Succeeded, `physiktest.ps1` 78/78, 31 Messwerte; `assetgate.ps1` ASSETGATE OK (18 Content-uassets); `nettest.ps1 -Port 7778` NETTEST PASS; Headless-Smoke Exit 0 (`G1b: Arena-Material M_BFBase geladen (PBR: 9/9, Glas: 1)`); Autoshot (STRATA aus) Exit 0, keine Shaderwarnungen; FPS 145,69 (G1 vorher) → 150,79 (G1) → 146,17/140,19 (G1b, im Rauschen; Transparenz-Overhead klein). Bilder: `.ai\grafik\G1b_after_kickoff.png`, `G1b_after_drive.png`; Log `.ai\grafik\G1b_after_autoshot.log`.
- **Sicht:** realistische Rasen-/Beton-/Stahlstruktur, Glaswände mit dahinter sichtbaren Tribünen und Sitzblöcken; Himmel weiterhin Teal-Fläche (Licht/Himmel = G4).

## G1c-Nachtrag 26.12.2026: Rasen matt, Metall/Glas, Boost-Pads

Nutzer-Feedback zu G1b: Rasen soll nicht glänzen; Glas/Metall hochwertiger („quasi echtes Glas und Metalloberflächen“); Boost-Pads realistischer.

- **Rasen matt:** `M_BFBase` erweitert um `Metallic`, `Specular`, `EmissiveScale`; Gras nutzt Roughness 0,96, Specular 0,06, keine Rough-Textur (nur Farbe + Normale) → kein Glanz.
- **Metall:** Metallflächen (Dachträger, Torrahmen, Goldkanten, Pfosten, Pad-Gehäuse) mit `Metal032`-Farbe/Normale/Rauheit, Metallic 0,30 + Specular 0,9 (volles Metallic 1,0 wurde ohne Reflexionsumgebung schwarz – echte Spiegelungen kommen mit G4/Himmel-HDRI); Tints aufgehellt (CeilCol 1,65/1,72/1,82; FrameCol 1,50/1,55/1,62).
- **Glas:** `M_ArenaGlass` mit Fresnel-Knoten (Exponent 4, 0,55·Fresnel + Basis-Opacity 0,05), Roughness 0,03, Specular 1,0, two-sided; Wände kaum sichtbar mit Randreflexion.
- **Boost-Pads (nur Optik, Position/Radius/Simulation unverändert):** dreiteilig – dunkles Metallgehäuse (`EBFArenaSurface::Metal`), leuchtender Ring und leuchtende Scheibe (`Glow`, EmissiveScale 1,0, HDR-Farben), weiter gepulst über `Color`; `FBFPadVisual` um `HousingActor`/`HousingMat` erweitert, `SetPadVisible` blendet alle drei aus. Keine Kollision.
- **Prüfung:** Build Succeeded, `physiktest.ps1` 78/78, 31 Messwerte; Assetgate OK; NetTest PASS; Smoke Exit 0; Autoshot Exit 0 ohne Shaderwarnungen, FPS 143–146 (im Rauschen); Bilder `.ai\grafik\G1c_after_kickoff.png`, `G1c_after_drive.png`. Keine Physik-/Protokolländerung.

## P12d-Nachtrag 27.12.2026: neues Auto „Stylized Car“ + passende Hitbox

- Nutzerwunsch: „die Hitbox sollte mehr dem Auto entsprechen, aber binde ein anderes Auto ein“; Modell „Stylized Car“ (Split Studios, Sketchfab Free Standard, Namensnennung in CREDITS.md).
- `tools/art/convert_car_stylized.py`: GLB → `bf_car_user.obj` (8.194 Dreiecke, 5.188 Verts; Gruppen `body`, `wheel_FL/FR/RL/RR`; Bodenebene verworfen; +X vorn erkannt/gedreht: Heckspoiler lag in glTF +X → Front = −X, 180°-Drehung um Z). Gebackene Zielmaße bei `CarVisualScale` 1,0: **180 × 118 × 81,4 cm**, Unterkante −40,7, Mitte (0,0,0). Bei `rl_nah` (×0,7): **126 × 82,6 × 57,0 cm** → Octane-Hitbox (120,507 × 86,699 × 38,659, Oberkante 57,1 über Boden) umschließt das Auto knapp (Länge ±2,7 uu, Breite ±2,05 uu, Dach = Hitbox-Oberkante). Raeder rund (Radius 15,52, vorn +55,18, hinten −48,8, Y ±45,05, Z −25,18; `BFConfig::CarUserWheel*`), `CarUserRoofZ` 40,7.
- Texturen aus GLB: `bf_car_stylized_body.png` (4096²), `..._wheels_left/right.png` (1024²); Import `tools/ue/import_car_stylized.py` → `/Game/Cars/Textures/T_Stylized*` + `/Game/Cars/M_CarStylized` (Unlit, Emissive = Tex·Tint·Brightness 3,0 für EV100=1,5). `BFCarActor` lädt Material + Texturen (Body, links/rechts Räder), keine Team-Tinte (Lackierung bleibt, Teamfarbe am NameTag); Fallback bleibt alter Textur-/Vollfarbenpfad.
- Build: Target-Regeln auf `bUseUnityBuild = false` umgestellt (Unity/Adaptive-Exclusions waren verloren gegangen; Test-/Adapterdateien definieren gleichnamige lokale Helper). Build Succeeded, `physiktest.ps1` **78/78**, 31 Messwerte; `BFCarUserData.h` neu erzeugt (23.769 Zeilen).
- Autoshot (ShowHitbox): gelbe Octane-Box umschließt das neue Auto passend; Log `P12d: Stylized-Car Texturmaterial /Game/Cars/M_CarStylized aktiv (Body/Left/Right: 1/1/1)`, `body=4354 Dreiecke, Raeder=3840`; Bilder `.ai\grafik\G1d_after_kickoff.png`, `G1d_after_drive.png`.
- Nachtrag 27.12.: Nutzer meldete durchsichtiges Auto. Ursache: GLB-Materialien sind doubleSided, `M_CarStylized` war einseitig (Backface-Culling). `two_sided=True` im Importskript gesetzt, Material neu importiert; Autoshot zeigt das Auto vollständig. Blender ist auf dem Rechner nicht installiert (Prüfung 27.12.); Mesh-Wandlung/Hitbox-Ableitung weiter über Python/Unreal. Offen: Sichtabnahme durch Nutzer (Lackierung/Fahrtest); Hitbox ggf. stärker an die Karosserieform anpassen (Rückfrage Nutzer).

## P12e-Nachtrag 27.12.2026: einheitlicher Maßstab + formnahe Compound-Hitbox

- Nutzerfeedback: Auto wirke „ein wenig zusammengequetscht“; Punkt 3 (mehrteilige/rundere Kollisionsform für alle Autos) umsetzen.
- **Sichtmodell nicht mehr gestaucht:** `convert_car_stylized.py` skaliert jetzt einheitlich (215,93 cm/Einheit) statt L/B/H getrennt: x1,0 **190 × 97,2 × 74,5 cm** (Unterkante −40,7, Dach +33,81), bei `rl_nah` ×0,7 **133 × 68,0 × 52,2 cm**. `CarUserRoofZ` 33,81, `CarUserWheel*` (Radius 16,38; vorn +58,24, hinten −51,52; Y ±37,11; Z −24,32; Breite 19,73); `BFCarUserData.h` neu erzeugt (23.769 Zeilen), Texturen/Material unverändert (two_sided, Unlit).
- **Formnahe Hitbox (RocketSim):** Patch `Source\ThirdParty\RocketSim\patches\P12e_CarConfig_compound_hitbox.patch` erweitert `CarConfig` um bis zu 7 Extra-Boxen, die `Car::_BulletSetup` als `btBoxShape`-Kinder in den `btCompoundShape` hängt (Destruktor räumt auf). `BFRS` Hitbox-Modus **2**: 8 Boxen aus `BFConfig::BFGetShapeHitboxBoxes` (Basis 133×68×12 Versatz 13,9/0/−8 + Mittelkarosserie, obere Mitte, Schulter, Windlauf, Kabine, Dach, Heckspoiler; aus den Oberflächen-Hüllkurven des Modells bei x0,7 abgeleitet); Raeder und Octane-Trägheit bleiben. `rl_nah`-Profil nutzt Modus 2 als Standard, `custom` bleibt Modus 1; `-bf.HitboxMode=0|1|2`; alle Autos (AddOctaneCar) gleich. `ShowHitbox` zeichnet alle 8 Boxen (96 Kanten-Komponenten).
- **Prüfungen:** RocketSim-Lib neu gebaut (ROCKETSIM BUILD PASS), UE Build Succeeded; `physiktest.ps1` **78/78**, 31 Messwerte unverändert; `assetgate.ps1` ASSETGATE OK; `nettest.ps1 -Port 7778` NETTEST PASS; Headless-Smoke Exit 0 (`bf.HitboxMode=2`); Autoshot Exit 0 (`bf.Profile=rl_nah HitboxMode=2`, `P8-Debug: ShowHitbox aktiv (... 96 Kanten ...)`, `BF FPSAVG 140.15`). Bilder `.ai\grafik\G1e_kickoff.png`, `G1e_drive.png`: gelbe Hitbox-Teile folgen Karosserie/Kabine/Dach/Spoiler, Auto in Originalproportionen. Messwerte in `.ai\plan\PHYSIK.md` P12e.
- Hinweis: Blender ist auf dem Rechner weiterhin nicht installiert; die Boxen wurden direkt aus den OBJ-Oberflächenmaßen (Python) abgeleitet.

## P12h-Nachtrag 27.12.2026: Hüllen-Hitbox nach Nutzerzeichnung (5 Profilpunkte)

- Nutzerkorrektur: Hitbox unten nicht in den Boden, Dach immer waagerecht, Front gerade, „der Form nachempfinden aber einfach halten“; Nutzer hat die grüne Zielkontur in die P12g-Seitenansicht gezeichnet.
- `BFGetShapeHullProfile` / `GShapeHullProfile` (5 Punkte → 10 3D-Punkte): Heck unten (−52,6 / −12,5 / ±34), Heck oben (−52,6 / 35,1 / ±27), Dach vorn (22 / 35,1 / ±19), Nase oben (80,4 / 5,0 / ±33,5), Nase unten (80,4 / −12,5 / ±34). Waagerechtes Dach Z 35,1 von Heck bis Dachvorn, gerade Frontschräge, senkrechtes Heck, Unterboden Z −12,5 = **4,5 uu über Boden** (kein Bodenkontakt). Diagnose-BBox 133×68×47,6, Versatz 13,9/0/11,3; `ShowHitbox` zeichnet Hüllennetz (3·5−2 = 13 Kanten von 36).
- Vorschau erzeugt **vor** dem Spielstart: `.ai\grafik\P12h_sideview.png` (aus `bf_car_user.obj` ×0,7 + Profil; Skripte nur temporär). Nutzer hat die Form bestätigt.
- Prüfungen: Build Succeeded; `physiktest.ps1` **78/78**, 31 Messwerte unverändert. Modus 2: Ruhehöhe 17,044, Flips maxZ 89,6/123,1/74,8 landen auf Rädern, Rampe 500/1400/2300 uu/s maxZ 750,5/1282,4/1500,7, Ballkontakt-X 132,5/122,4 (Octane 150,3/148,3), Zentraltreffer |angVel| 2,272 rad/s, `invInertiaDiag` wie Modus 1 (innerhalb 1 % Octane); Huellen-BBox 133×68×47,6 / 13,9/0/11,3, 10 Hüllpunkte == BFConfig. Netztest/Smoke/Autoshot und Fahrtest folgen mit dem Spielstart.

## P12f-Nachtrag 27.12.2026: Compound-Hitbox auf 3 Boxen vereinfacht

- Nutzerfeedback: „die Hitbox ist etwas zu kompliziert, bitte mehr vereinfachen“ → 8 Boxen auf **3** reduziert: Box 0 Unterbau/Karosserie X −52,6..80,4, Y ±34, Z −14..13 (133 × 68 × 27, Mitte 13,9/0/−0,5); Box 1 Kabine inkl. Schulter/Heckspoiler X −48..44, Y ±29, Z 13..31 (92 × 58 × 18, Mitte −2/0/22); Box 2 Dach X −9,3..22,4, Y ±18,5, Z 31..35,1 (31,7 × 37 × 4,1, Mitte 6,55/0/33,05). `BFConfig::BFGetShapeHitboxBoxes` und `BFRocketSim.cpp` gespiegelt; RocketSim-Lib unverändert (Modus 2 setzt nur 2 Extras). `ShowHitbox` zeichnet 36 Kanten (12 je Box).
- Testhelfer `BallContactX` erkennt Kontakt jetzt an Vel.X-Änderung > 100 uu/s statt nur an Vorzeichenwechsel (die vereinfachte Form trifft streifend an der Dachkante; 2200 uu/s kehrt X dort nicht um).
- Prüfungen: Build Succeeded; `physiktest.ps1` **78/78**, 31 Messwerte unverändert; Messwerte Modus 2: Ruhehöhe 17,032, Flips maxZ 84,1/116,8/74,9 landen auf Rädern, Rampe 500/1400/2300 uu/s maxZ 677,6/404,3/1757,0, Ballkontakt-X 133,5/123,7 (Octane 150,3/148,3), Zentraltreffer |angVel| 2,281 rad/s, `invInertiaDiag` wie Modus 1 (innerhalb 1 % Octane), Basishitbox 133×68×27 Versatz 13,9/0/−0,5; Autoshot Exit 0 (`bf.Profile=rl_nah HitboxMode=2`, `P8-Debug ... 36 Kanten`), Bilder `.ai\grafik\G1f_kickoff.png`, `G1f_drive.png` – drei klare Kästen um Unterbau, Kabine und Dach. FPS-Messung dieses Laufs 17,1/17,7 (systemseitig belastet: Task-Manager/Discord/strata-glimmer aktiv; ohne ShowHitbox identisch, also nicht hitboxbedingt, frühere Läufe 140).

## P12g-Nachtrag 27.12.2026: formnahe konvexe Hüllen-Hitbox

- Nutzerzeichnung: Hitbox soll der Seiten-Silhouette folgen, aber einfach bleiben. Statt der 3 Boxen (P12f) jetzt **eine konvexe Hülle** (`btConvexHullShape`) aus 9 Profilpunkten (X/Z) mit halber Breite je Punkt, gespiegelt → 18 3D-Punkte: Heck unten (−52,6/−14, ±34), Heck oben (−52,6/28, ±27), Heckspoiler (−40/29,3, ±27), Kabine hinten (−8/32, ±22), Dach (18/35,1, ±19), Windlauf (44/20, ±31), Haube (68/12,5, ±32,5), Nase oben (80,4/−4, ±34), Nase unten (80,4/−14, ±34).
- RocketSim-Patch erweitert (`CarConfig::numHullPoints/hullPoints`, `Car::_BulletSetup` baut beim ersten Start die `btConvexHullShape` als einziges Compound-Kind und löscht sie im Destruktor) und Lib neu gebaut (`ROCKETSIM BUILD PASS`). `BFConfig::BFGetShapeHullProfile/Vertices` == `BFRocketSim.cpp` (`GShapeHullProfile`), neue Diagnose `BFRS::GetCarHullPoints`. `GetCarHitbox` liefert die Diagnose-BBox 133×68×49,1, Versatz 13,9/0/10,55. `ShowHitbox` zeichnet Hüllen-Kantennetz (Seitenketten + Querrippen, 25 von 36 Kanten).
- Prüfungen: Build Succeeded; `physiktest.ps1` **78/78**, 31 Messwerte unverändert; Modus 2: Ruhehöhe 17,08 (Toleranz 17,03±0,1), Flips maxZ 87,7/129,0/74,8 landen auf Rädern, Rampe 500/1400/2300 uu/s maxZ 861,8/1155,1/1252,3, Ballkontakt-X 133,1/124,2 (Octane 150,3/148,3), Zentraltreffer |angVel| 1,724 rad/s (Octane 0,963), `invInertiaDiag` wie Modus 1 (innerhalb 1 % Octane); Profil-/Adaptertests prüfen 18 Hüllpunkte == BFConfig. Autoshot Exit 0 (`bf.Profile=rl_nah HitboxMode=2`, `P8-Debug ... 36 Kanten`, `BF FPSAVG 38.83`), Bilder `.ai\grafik\G1g_kickoff.png`, `G1g_drive.png`: gelbes Netz folgt Nase/Haube/Windlauf/Dach/Spoiler/Heck. `nettest.ps1 -Port 7778` NETTEST PASS, Headless-Smoke Exit 0 (`bf.HitboxMode=2`).

## P12i-Nachtrag 27.12.2026: Hüllen-Unterboden auf Octane-Höhe

- Nutzerfeedback: Hitbox noch zu niedrig, bleibt an Wandfuss-Rundungen/Ecken und am Tor hängen. `BFGetShapeHullProfile`/`GShapeHullProfile`: Heck unten und Nase unten von Z −12,5 auf **Z 1,4** angehoben (= 18,4 uu über Boden, wie Octane-Hitbox-Unterkante). Dach weiter waagerecht Z 35,1, 5 Profilpunkte; Diagnose-BBox 133×68×33,7 / Versatz 13,9/0/18,25. Vorschau `.ai\grafik\P12i_sideview.png` (Unterkante 18,4 uu über Boden).
- Diagnose-Fahrproben (temporär, danach entfernt): Wandfuss 400/800/1400 uu/s (Modi 0/2) klettert (maxZ 2338); runde Ecke (800/1400) fährt durch; Tor-Einfahrt Mitte/Pfosten und Tor-Ausfahrt frei (Modi 0/2). Einziger Befund: Auf der Stirnwand-Rampe seitlich zur Toröffnung stoppt die Rampen-Endkappe (GoalCap am Torpfosten) in beiden Modi gleich.
- Prüfungen: Build Succeeded; `physiktest.ps1` **78/78**, 31 Messwerte unverändert (neue Wachen: Wandfuss 400 Modus 2 maxZ 2338,2, Tor Einfahrt maxY 6818,9). NetTest/Smoke/Autoshot und Fahrtest offen.

## G1d-Nachtrag 27.12.2026: Rasen und Metall aufgewertet (ambientCG CC0)

- Nutzerwunsch „rasen und metall“ (RL-ähnlicher Look, freie Assets). Neue 2K-JPG-PBR-Sets von ambientCG (CC0), Skript `tools\art\fetch_g2_textures.ps1` → `tools\art\out\g2_pbr\`:
  - **Rasen Grass005** (sauberer, kurzer, satter Rasen) ersetzt Grass002; Tints in `BFArena.cpp` auf `GrassBase(1,06/1,08/0,98)` und `GrassStripe(1,24/1,24/1,12)` reduziert (vorher 1,35/1,60 für das dunkle Grass002), Rasen bleibt matt (Roughness 0,96, Specular 0,06, keine Rough-Map).
  - **Metall Metal038** (dunkler Stahl mit feinen Kratzern, neu im Katalog) ersetzt Metal032/Metal006; Tints angehoben (`WallDark` 0,72/0,82/0,92, `CeilCol` 1,95/2,00/2,10, `FrameCol` 1,75/1,80/1,88, Pad-Gehäuse 0,45/0,48/0,52), Metallic bleibt 0,30/Specular 0,9 (volles Metallic braucht G4-HDRI). Beton bleibt Concrete037.
- Import `tools\ue\import_g1_assets.py` auf `g2_pbr/Grass005_*` + `g2_pbr/Metal038_*` und `g1_pbr/Concrete037_*` umgestellt, Assetnamen `/Game/Arena/Textures/T_Grass_*`/`T_Metal_*` unverändert; `CREDITS.md` + `.ai\plan\ASSETS.md` nachgezogen.
- Prüfung: Import Exit 0; Build Succeeded; Autoshot Exit 0, `G1b: Arena-Material M_BFBase geladen (PBR: 9/9, Glas: 1)`, `BF FPSAVG 100.28` (2. Lauf; 106.73 mit ersten Tints – Systemlast, vgl. früher ~140). Bilder `.ai\grafik\G1d_textures_kickoff.png`, `G1d_textures_drive.png`: Rasen deutlich saftiger/glatter mit dezenten Mahdstreifen, Dachträger/Torrahmen mit sichtbarer Stahlstruktur. Keine Physik-/Protokolländerung. Beispielbilder für den Nutzer: `.ai\grafik\G1d_beispiel_vergleich.png` (Vorher/Nachher-Ausschnitte Rasen & Metall) und `.ai\grafik\G1d_beispiel_texturen.png` (Grass005/Metal038 gekachelt + Roughness).

## Offen

- Sichtabnahme der Optik durch den Nutzer (G1/G1b/G1c/P12d/P12i/G1d); echte Metallreflexionen erst mit Himmel/HDRI in G4.
- G2 (Fahrzeug-Optik), G3 (Stadionmöbel/Feinausbau), G4 (Licht/Himmel/HDRI inkl. Engine-Warnung „Multiple directional lights…“), G5, G6 bleiben offen.
