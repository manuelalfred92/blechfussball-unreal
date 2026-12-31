# Credits und Drittanbieter

Dieses Spiel nutzt keine Dateien des Originalspiels Rocket League.

## RocketSim
- MIT-Lizenz, Copyright (c) 2022 ZealanL.
- Commit c2baacb8f4b441dd8505e63c2aeb5a1679b60b02, eingebunden unter `Source/ThirdParty/RocketSim/` (Lizenzkopie dort) und als Modul `Source/BFRocketSim/`.
- Lokale Anpassungen P12e (Compound-Hitbox im `CarConfig`: `numExtraHitboxes`/`numHullPoints`) und P12l (Boost-Pad nur bei `boost < BOOST_MAX`); Patches unter `Source/ThirdParty/RocketSim/patches/`. Die fruehere Anpassung P11-6/P11-7 (Arena 1,15×: `ARENA_EXTENT_X/Y` 4710,4/5888, `ARENA_HEIGHT` 2355,2) ist am 28.12.2026 mit P13 zurueckgenommen: `src/RLConst.h` wieder im Original (4096/5120/2048), Patch geloescht. `RocketSim.lib` (Win64) und `libRocketSim.a` (Linux, Cross-Clang 20.1.8) aus c2baacb8 + P12e/P12l neu gebaut; Hinweis unter `Source/ThirdParty/RocketSim/README.md`.
- Lokale Anpassung P12l (28.12.2026): `src/Sim/BoostPad/BoostPad.cpp` sammelt einen Pad nur noch bei `boost < BOOST_MAX` ein (wie RL und der Legacy-Messstand; vorher wurde auch bei 100 Boost eingesammelt); Patch `Source/ThirdParty/RocketSim/patches/P12l_BoostPad_fullboost.patch`; `RocketSim.lib` neu gebaut (`tools/build_rocketsim.ps1` prueft `BF-Patch P12l`).
- Hinweis des Autors in der README: Vom Verkauf eines spielbaren Rocket-League-Klons wird abgeraten; vor einer Veröffentlichung erneut prüfen.

## Standard-Auto "Street Hatchback Polvora" (Kayque Rotondo, CC0 1.0)

- Modell `street_hatchback_polvora.glb` aus "rally-cars-low-poly-3d-models" von **Kayque Rotondo**, CC0 1.0, https://github.com/kayquer/rally-cars-low-poly-3d-models (gleiches Paket wie die CC0-Katalogautos unten). Quelle im Projekt: `tools/art/cars_src/standard.glb`.
- Kennzeichen-Material entfernt (Text in der Quelltextur), Teamfarben und PBR-Texturen ueber `tools/art/convert_cars.py -- standard` -> `/Game/Cars/Pack/standard` (`M_CarPBR`). Masse im Spiel 130 x 69,7 x 44,1 uu; die Hitbox blieb unveraendert (P12e leitet sie aus den frueheren Sichtmassen ab).
- Am 29.12.2026 ersetzte es das Sichtmodell "Stylized Car" (Split Studios, Sketchfab Free Standard). Dessen Lizenz verbietet die Abgabe als Standalone-Datei; die oeffentlich im Repository liegenden Dateien (OBJ, Texturen, uassets, eingebettete Kopie) wurden entfernt, der Code-Fallback geloescht, und am 31.12.2026 auch aus dem gesamten Git-Verlauf (samt Tags) entfernt.

## Baelle (nur Optik, umschaltbar)
- **Blechball:** eigenes Erzeugnis, Geometrie im Code (`Source/Blechfussball/BFBallMesh.h`), Material `/Game/Ball/M_BallBlech`. Keine Fremddateien.
- **Leder:** "Dirty Football" von **Rohit Seervi**, Poly Haven, https://polyhaven.com/a/dirty_football, **CC0 1.0**. Quellen `tools/art/ball_ph/` (L9 30.12.2026: 4K-JPGs, 4096×4096: `leder_diff.jpg` 5,6 MB, `leder_nor_dx.jpg` 9,1 MB, `leder_arm.jpg` 4,7 MB), Import `tools/ue/import_balls.py` -> `/Game/Ball/Leder`.
- Das fruehere Ballmodell "Simple soccer football" (ohne Lizenzdatei) ist am 29.12.2026 entfernt worden, am 31.12.2026 auch aus dem Git-Verlauf und den alten Release-Paketen (v0.1.3 bis v0.1.6).
## Früheres Nutzer-Auto (Mint, CC0 1.0, nicht mehr als Sichtmodell verwendet)

- Auto-Modell `mint-drivable-low-poly-blue-car.glb` (GLB-`asset.copyright` = „CC0 1.0", Generator „Mint, mint.gg") und die ZIP-Variante `low-poly-blue-car-obj.zip` (`.obj`/`.mtl`/`diffuse.jpg`), bereitgestellt durch den Nutzer; spaeter durch das CC0-Standard-Auto ersetzt (alte Dateien nur noch historisch in `tools/art/out/bf_car_user_diffuse.jpg` / Generator `convert_car_user.py`).

## Bullet Physics
- In `RocketSim.lib` enthalten; zlib-Lizenz (Datei `Source/ThirdParty/RocketSim/Bullet-LICENSE.txt`).

## Texturen und HDRIs
- Vorgesehen: CC0-Assets von Poly Haven und ambientCG (Liste im Projekt unter `.ai/plan/ASSETS.md`). Konkrete Zuordnung und Lizenzen werden beim Import in G1 ergänzt.

## HDRI-Himmel (G2, Poly Haven)
- HDRI **„Kloppenheim 05 (Pure Sky)“** von **Greg Zaal** (Original) und **Jarod Guest** (Sky Edits), Poly Haven, https://polyhaven.com/a/kloppenheim_05_puresky – Lizenz **CC0 1.0** (keine Namensnennung erforderlich; Quelle hier genannt).
- 8K-Radiance-HDR: `tools\art\out\g2_sky\kloppenheim_05_puresky_8k.hdr` (8192×4096, 63.978.009 Bytes, Skript `tools\art\fetch_g2_sky.ps1`; L9 30.12.2026: 2K → 8K, Import ergibt 4096er-Würfelkanten, uasset 27,0 MB).
- UE-Import `tools\ue\import_g2_sky.py` → `/Game/Arena/Textures/T_SkyHDRI` (TextureCube) + `/Game/Arena/Materials/M_BFSky` (Unlit: Cube-Sample in Blickrichtung × Intensity). Verwendet in `BFArena.cpp` für die Himmelsfläche über der Arena und als SkyLight-„Specified Cubemap“ (Umgebungslicht + Reflexionen für Metall/Glas).

## CC0-PBR-Texturen (G1b, ambientCG)
- Lizenz: CC0 1.0 (keine Namensnennung erforderlich; Quelle/Hersteller: ambientCG).
- Grass005 (2K-JPG, satter kurzer Rasen; G2-Nachtrag 27.12.2026, ersetzt Grass002), https://ambientcg.com/view?id=Grass005 - `tools\art\out\g2_pbr\Grass005_Color.jpg`, `Grass005_NormalGL.jpg`, `Grass005_Roughness.jpg` (Skript `tools\art\fetch_g2_textures.ps1`).
- Metal038 (2K-JPG, dunkler Stahl mit Kratzern; G2-Nachtrag 27.12.2026, ersetzt Metal032/Metal006), https://ambientcg.com/view?id=Metal038 - `tools\art\out\g2_pbr\Metal038_Color.jpg`, `Metal038_NormalGL.jpg`, `Metal038_Roughness.jpg` (Skript `tools\art\fetch_g2_textures.ps1`).
- Concrete037 (2K-JPG), https://ambientcg.com/view?id=Concrete037 - `tools\art\out\g1_pbr\Concrete037_Color.jpg`, `Concrete037_NormalGL.jpg`, `Concrete037_Roughness.jpg`.
- Frueher verwendet (nicht mehr aktiv): Grass002 und Metal032 (`tools\art\out\g1_pbr\Grass002_*` / `Metal006_*`, Skript `tools\art\fetch_g1_pbr.ps1`).
- Download-/Extraktionsskript: `tools\art\fetch_g1_pbr.ps1` (Zips unter `tools\art\out\g1_pbr\_zips\`). Die JPGs liegen nicht in `Content` — nur die daraus importierten `uasset`-Texturen `/Game/Arena/Textures/T_Grass_*`, `T_Metal_*`, `T_Concrete_*` sowie die eigenen Defaults `T_White` / `T_FlatNormal` (im Fetch-Skript erzeugt). Verwendet über `M_BFBase` / `M_ArenaGlass` (Import: `tools\ue\import_g1_assets.py`).

## Eigene G1-Texturen (Grafik-Paket G1)
- Eigene prozedurale Graustufen-Texturen, erzeugt mit `tools/art/gen_g1_textures.py` (`T_Grass`, `T_Metal`, `T_Wall`, `T_Ceiling` unter `tools/art/out/g1/`), importiert mit `tools/ue/import_g1_assets.py` nach `/Game/Arena/Textures/` und verwendet über das eigene Master-Material `M_BFBase`. Keine Fremddateien, keine Lizenz; die Texturen multiplizieren nur die bisherige Arena-Farbe.

## Eigene Erzeugnisse
- Platzhalter-Meshes: `tools/art/gen_assets.py` (Auto v1, Ball), `gen_car_v2.py` (Karosserie v2), `gen_goal_net.py` (Tornetz), `gen_stadium.py` (Tribüne, Lichtmast, Bande).
- G3 (28.12.2026): Abgerundeter Torrahmen und abgerundeter Torraum innen (ProceduralMesh `BuildGoalFrameMesh`/`BuildGoalInteriorMesh` in `BFArena.cpp`) sowie Flutlicht-Bänke (Engine-Boxen) – eigene Erzeugnisse, keine Fremddateien. Ein erster Tornetz-Versuch (Masken-Mesh + `M_BFNet`) wurde nach Nutzerfeedback (Flackern) wieder entfernt.
- G3-Nachtrag 12 (28.12.2026): Feldtexturen `T_FieldMask`/`T_FieldStripe` (`tools/art/gen_field_mask.ps1`, eigene erzeugte Texturen) und Bodenmaterial `M_BFField` (`tools/ue/import_g3_field.py`) – alle Bodenmarkierungen und Mähstreifen als Textur auf der Bodenplatte, keine Fremddateien. Nachtrag 28.12.2026: `T_FieldLed` (eigene erzeugte LED-Maske für die Feldlinien) ergänzt, `T_FieldMask` enthält nur noch die Torraum-Flächen.
- Seit 29.12.2026 ersetzt eine Berechnung im Material (`tools/ue/field_hlsl.py`, eigenes Erzeugnis) diese Feldtexturen; Rasenhalme (`BFGrass.cpp`, `T_GrassHeight`) sind ebenfalls eigene Erzeugnisse.
- **Keiler** (waehlbares Auto, Index 9, seit 30.12.2026): eigenes Erzeugnis, kein Fremdmaterial. Modell per `tools/art/gen_car_keiler.py` (Blender) -> `tools/art/own_cars/keiler.glb`; Masse und Radlagen an der Octane-Hitbox, Metalliclack (Metall 0,85). Teamfarben/Texturen ueber `tools/art/convert_cars.py -- keiler` (4096 px) und `tools/ue/import_cars.py` nach `/Game/Cars/Pack/keiler`. Form und Farbe frei entworfen.
- **Mammut** (Renn-Van), **Bueffel** (Muscle-Car), **Elch** (Pick-up), **Skorpion** (Buggy) (waehlbare Autos, Index 10-13, seit 30.12.2026): eigene Erzeugnisse, kein Fremdmaterial, keine Marken. Modelle per `tools/art/gen_car_{mammut,bueffel,elch,skorpion}.py` auf `tools/art/cage_kit.py`/`own_car_kit.py` (Blender) -> `tools/art/own_cars/*.glb`, Texturen und Import wie Keiler nach `/Game/Cars/Pack/<id>`.
- Übriger Code und alle übrigen Assets: eigenes Projekt.

## Unreal Engine
- Unterliegt den Lizenzbedingungen von Epic Games (Hinweis; kein Text kopiert).

## Waehlbare Autos (BFCarCatalog.h, Import `tools/ue/import_cars.py` nach `/Game/Cars/Pack`)
Quellen in `tools/art/cars_src/`, Umwandlung `tools/art/convert_cars.py` (Teamfarbe und Licht eingebacken, Masse angepasst, Raeder getrennt).

- **Turquesa, Pudim, Faisca, Itatiaia, Vibora**: "rally-cars-low-poly-3d-models" von Kayque Rotondo, CC0 1.0, https://github.com/kayquer/rally-cars-low-poly-3d-models
- **Hatchback**: "Car Hatchback" von Kay Lousberg, CC0 1.0, https://poly.pizza/m/BG0KAhmGDt
- **Kompakt GT**: "(FREE) 1995 Fiat Punto GT" von lionsharp, **CC BY 4.0**, https://sketchfab.com/3d-models/48db6facb4b64e99b60f36b8c01185e1 - geaendert: Markenzeichen/Kennzeichen entfernt, Dreiecke reduziert, Masse und Farben angepasst.
- **Transporter**: "(FREE) Zuk 3D model" von lionsharp, **CC BY 4.0**, https://sketchfab.com/3d-models/bb4OJb5V4L0hgYjM3vtGvPB7ZMt - geaendert wie oben.
- CC BY 4.0: https://creativecommons.org/licenses/by/4.0/