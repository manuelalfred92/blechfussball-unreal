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

## Offen

- Sichtabnahme der Optik durch den Nutzer (G1/G1b/G1c); echte Metallreflexionen erst mit Himmel/HDRI in G4.
- G2 (Fahrzeug-Optik), G3 (Stadionmöbel/Feinausbau), G4 (Licht/Himmel/HDRI inkl. Engine-Warnung „Multiple directional lights…“), G5, G6 bleiben offen.
