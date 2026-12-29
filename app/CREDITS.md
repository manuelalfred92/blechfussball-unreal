# Credits und Drittanbieter

Dieses Spiel nutzt keine Dateien des Originalspiels Rocket League.

## RocketSim
- MIT-Lizenz, Copyright (c) 2022 ZealanL.
- Commit c2baacb8f4b441dd8505e63c2aeb5a1679b60b02, eingebunden unter `Source/ThirdParty/RocketSim/` (Lizenzkopie dort) und als Modul `Source/BFRocketSim/`.
- Lokale Anpassungen P12e (Compound-Hitbox im `CarConfig`: `numExtraHitboxes`/`numHullPoints`) und P12l (Boost-Pad nur bei `boost < BOOST_MAX`); Patches unter `Source/ThirdParty/RocketSim/patches/`. Die fruehere Anpassung P11-6/P11-7 (Arena 1,15×: `ARENA_EXTENT_X/Y` 4710,4/5888, `ARENA_HEIGHT` 2355,2) ist am 28.12.2026 mit P13 zurueckgenommen: `src/RLConst.h` wieder im Original (4096/5120/2048), Patch geloescht. `RocketSim.lib` (Win64) und `libRocketSim.a` (Linux, Cross-Clang 20.1.8) aus c2baacb8 + P12e/P12l neu gebaut; Hinweis unter `Source/ThirdParty/RocketSim/README.md`.
- Lokale Anpassung P12l (28.12.2026): `src/Sim/BoostPad/BoostPad.cpp` sammelt einen Pad nur noch bei `boost < BOOST_MAX` ein (wie RL und der Legacy-Messstand; vorher wurde auch bei 100 Boost eingesammelt); Patch `Source/ThirdParty/RocketSim/patches/P12l_BoostPad_fullboost.patch`; `RocketSim.lib` neu gebaut (`tools/build_rocketsim.ps1` prueft `BF-Patch P12l`).
- Hinweis des Autors in der README: Vom Verkauf eines spielbaren Rocket-League-Klons wird abgeraten; vor einer Veröffentlichung erneut prüfen.

## Sichtmodell „Stylized Car“ (Split Studios, Sketchfab Free Standard)

- Modell „Stylized Car“ von **Split Studios** (https://sketchfab.com/splitcg), https://sketchfab.com/3d-models/stylized-car-0323feeb81e84e67a13acc964b6c609b
- Lizenz: **Sketchfab Free Standard** (https://sketchfab.com/licenses) – weltweite Nutzung, kommerziell und nicht-kommerziell, inkl. Bearbeitung; Namensnennung erforderlich (erfolgt hiermit).
- Vom Nutzer heruntergeladene Datei: `stylized_car.glb` (GLB 2.0, 17,8 MB, 8.194 Dreiecke inkl. Bodenebene; Texturen im GLB gebacken/unlit). Bodenebene wird nicht verwendet.
- Eingebaut als Sichtmodell über `tools/art/convert_car_stylized.py` → `tools/art/out/bf_car_user.obj` (Gruppen `body`/`wheel_FL/FR/RL/RR`), Texturen `tools/art/out/bf_car_stylized_{body,wheels_left,wheels_right}.png`, UE-Import `tools/ue/import_car_stylized.py` → `/Game/Cars/Textures/T_Stylized*` + `/Game/Cars/M_CarStylized` (Unlit, nur noch Rueckfall). Seit 29.12.2026 bearbeitete PBR-Fassung (Farben, Normal-/ORM-Texturen) ueber `tools/art/convert_cars.py` und `tools/ue/import_cars.py` -> `/Game/Cars/Pack/standard`. Eingebettete Fallback-Kopie `Source/Blechfussball/BFCarUserData.h`.
- Gebackene Maße (CarVisualScale 1,0, P12e einheitlicher Maßstab ohne Streckung): 190 × 97,2 × 74,5 cm, Unterkante −40,7, Dach +33,81; bei `rl_nah` (×0,7) 133 × 68,0 × 52,2 cm (Dach 52,2 uu ueber Boden). Die formnahe Compound-Hitbox (`BFConfig::BFGetShapeHitboxBoxes`, 8 Boxen) ist aus den Oberflächenmaßen dieses Sichtmodells abgeleitet (siehe `.ai\plan\PHYSIK.md` P12e).

## Ball-Sichtmodell "Simple soccer football" (Smirnoff Alexander, Nutzer-ZIP)

- Modell **"Simple soccer football" von Smirnoff Alexander**, vom Nutzer bereitgestelltes ZIP `Simple soccer football by Smirnoff Alexander - 57u6P7Sr7K0.zip` (`ball.obj`, `ball.mtl`, `black.jpg`, `white.jpg`).
- **Lizenz:** Im ZIP lag keine Lizenzdatei; Lizenz vor einer Veröffentlichung klären. Der Urheber Smirnoff Alexander wird hiermit genannt (Namensnennung). Keine Rocket-League-Datei.
- Quelle im Projekt: `tools\art\out\ball_user\`; Umwandlung `tools\art\convert_ball_user.py` → `tools\art\out\bf_ball_user.obj` (13.200 Dreiecke: 8.240 weiß, 4.960 schwarz; auf Radius 100 cm normiert, Winding für Unreal gedreht) und `bf_ball_white.jpg` / `bf_ball_black.jpg`; eingebettete Fallback-Kopie `Source\Blechfussball\BFBallUserData.h` (`tools\ue\gen_ball_user_embedded.ps1`).
- UE-Import `tools\ue\import_ball_assets.py` → `/Game/Ball/Textures/T_BallWhite`, `T_BallBlack` und `/Game/Ball/M_Ball` (Lit, Roughness 0,42, Specular 0,45). Sichtmodell in `BFBallActor` (zwei ProceduralMesh-Sektionen, sichtbarer Radius = `BallRadius` × `BallVisualScale`); Physik unverändert, frühere Kugel mit Cyan-Bändern nur noch Fallback.

## Früheres Nutzer-Auto (Mint, CC0 1.0, nicht mehr als Sichtmodell verwendet)

- Auto-Modell `mint-drivable-low-poly-blue-car.glb` (GLB-`asset.copyright` = „CC0 1.0", Generator „Mint, mint.gg") und die ZIP-Variante `low-poly-blue-car-obj.zip` (`.obj`/`.mtl`/`diffuse.jpg`), bereitgestellt durch den Nutzer; durch „Stylized Car“ ersetzt (alte Dateien nur noch historisch in `tools/art/out/bf_car_user_diffuse.jpg` / Generator `convert_car_user.py`).

## Bullet Physics
- In `RocketSim.lib` enthalten; zlib-Lizenz (Datei `Source/ThirdParty/RocketSim/Bullet-LICENSE.txt`).

## Texturen und HDRIs
- Vorgesehen: CC0-Assets von Poly Haven und ambientCG (Liste im Projekt unter `.ai/plan/ASSETS.md`). Konkrete Zuordnung und Lizenzen werden beim Import in G1 ergänzt.

## HDRI-Himmel (G2, Poly Haven)
- HDRI **„Kloppenheim 05 (Pure Sky)“** von **Greg Zaal** (Original) und **Jarod Guest** (Sky Edits), Poly Haven, https://polyhaven.com/a/kloppenheim_05_puresky – Lizenz **CC0 1.0** (keine Namensnennung erforderlich; Quelle hier genannt).
- 2K-Radiance-HDR: `tools\art\out\g2_sky\kloppenheim_05_puresky_2k.hdr` (2048×1024, Skript `tools\art\fetch_g2_sky.ps1`).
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