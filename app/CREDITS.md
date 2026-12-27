# Credits und Drittanbieter

Dieses Spiel nutzt keine Dateien des Originalspiels Rocket League.

## RocketSim
- MIT-Lizenz, Copyright (c) 2022 ZealanL.
- Commit c2baacb8f4b441dd8505e63c2aeb5a1679b60b02, eingebunden unter `Source/ThirdParty/RocketSim/` (Lizenzkopie dort) und als Modul `Source/BFRocketSim/`.
- Lokale Anpassung P11-6/P11-7 (26.12.2026): `src/RLConst.h` ARENA_EXTENT_X/Y auf 1,15× (4710,4/5888 uu) fuer die 15 % groessere Arena sowie ARENA_HEIGHT auf 1,15× (2355,2 uu) fuers hoehere Arenadach; `RocketSim.lib` aus c2baacb8 + dieser Aenderung neu gebaut; Patch und Hinweis unter `Source/ThirdParty/RocketSim/patches/` bzw. `README.md`.
- Hinweis des Autors in der README: Vom Verkauf eines spielbaren Rocket-League-Klons wird abgeraten; vor einer Veröffentlichung erneut prüfen.

## Sichtmodell „Stylized Car“ (Split Studios, Sketchfab Free Standard)

- Modell „Stylized Car“ von **Split Studios** (https://sketchfab.com/splitcg), https://sketchfab.com/3d-models/stylized-car-0323feeb81e84e67a13acc964b6c609b
- Lizenz: **Sketchfab Free Standard** (https://sketchfab.com/licenses) – weltweite Nutzung, kommerziell und nicht-kommerziell, inkl. Bearbeitung; Namensnennung erforderlich (erfolgt hiermit).
- Vom Nutzer heruntergeladene Datei: `stylized_car.glb` (GLB 2.0, 17,8 MB, 8.194 Dreiecke inkl. Bodenebene; Texturen im GLB gebacken/unlit). Bodenebene wird nicht verwendet.
- Eingebaut als Sichtmodell über `tools/art/convert_car_stylized.py` → `tools/art/out/bf_car_user.obj` (Gruppen `body`/`wheel_FL/FR/RL/RR`), Texturen `tools/art/out/bf_car_stylized_{body,wheels_left,wheels_right}.png`, UE-Import `tools/ue/import_car_stylized.py` → `/Game/Cars/Textures/T_Stylized*` + `/Game/Cars/M_CarStylized` (Unlit). Eingebettete Fallback-Kopie `Source/Blechfussball/BFCarUserData.h`.
- Gebackene Maße (CarVisualScale 1,0, P12e einheitlicher Maßstab ohne Streckung): 190 × 97,2 × 74,5 cm, Unterkante −40,7, Dach +33,81; bei `rl_nah` (×0,7) 133 × 68,0 × 52,2 cm (Dach 52,2 uu ueber Boden). Die formnahe Compound-Hitbox (`BFConfig::BFGetShapeHitboxBoxes`, 8 Boxen) ist aus den Oberflächenmaßen dieses Sichtmodells abgeleitet (siehe `.ai\plan\PHYSIK.md` P12e).

## Früheres Nutzer-Auto (Mint, CC0 1.0, nicht mehr als Sichtmodell verwendet)

- Auto-Modell `mint-drivable-low-poly-blue-car.glb` (GLB-`asset.copyright` = „CC0 1.0", Generator „Mint, mint.gg") und die ZIP-Variante `low-poly-blue-car-obj.zip` (`.obj`/`.mtl`/`diffuse.jpg`), bereitgestellt durch den Nutzer; durch „Stylized Car“ ersetzt (alte Dateien nur noch historisch in `tools/art/out/bf_car_user_diffuse.jpg` / Generator `convert_car_user.py`).

## Bullet Physics
- In `RocketSim.lib` enthalten; zlib-Lizenz (Datei `Source/ThirdParty/RocketSim/Bullet-LICENSE.txt`).

## Texturen und HDRIs
- Vorgesehen: CC0-Assets von Poly Haven und ambientCG (Liste im Projekt unter `.ai/plan/ASSETS.md`). Konkrete Zuordnung und Lizenzen werden beim Import in G1 ergänzt.

## CC0-PBR-Texturen (G1b, ambientCG)
- Lizenz: CC0 1.0 (keine Namensnennung erforderlich; Quelle/Hersteller: ambientCG).
- Grass002 (2K-JPG), https://ambientcg.com/view?id=Grass002 — `tools\art\out\g1_pbr\Grass002_Color.jpg`, `Grass002_NormalGL.jpg`, `Grass002_Roughness.jpg`.
- Metal032 (2K-JPG, grauer Stahl), https://ambientcg.com/view?id=Metal032 — `tools\art\out\g1_pbr\Metal006_Color.jpg`, `Metal006_NormalGL.jpg`, `Metal006_Roughness.jpg` (Zielnamen des Fetch-Skripts).
- Concrete037 (2K-JPG), https://ambientcg.com/view?id=Concrete037 — `tools\art\out\g1_pbr\Concrete037_Color.jpg`, `Concrete037_NormalGL.jpg`, `Concrete037_Roughness.jpg`.
- Download-/Extraktionsskript: `tools\art\fetch_g1_pbr.ps1` (Zips unter `tools\art\out\g1_pbr\_zips\`). Die JPGs liegen nicht in `Content` — nur die daraus importierten `uasset`-Texturen `/Game/Arena/Textures/T_Grass_*`, `T_Metal_*`, `T_Concrete_*` sowie die eigenen Defaults `T_White` / `T_FlatNormal` (im Fetch-Skript erzeugt). Verwendet über `M_BFBase` / `M_ArenaGlass` (Import: `tools\ue\import_g1_assets.py`).

## Eigene G1-Texturen (Grafik-Paket G1)
- Eigene prozedurale Graustufen-Texturen, erzeugt mit `tools/art/gen_g1_textures.py` (`T_Grass`, `T_Metal`, `T_Wall`, `T_Ceiling` unter `tools/art/out/g1/`), importiert mit `tools/ue/import_g1_assets.py` nach `/Game/Arena/Textures/` und verwendet über das eigene Master-Material `M_BFBase`. Keine Fremddateien, keine Lizenz; die Texturen multiplizieren nur die bisherige Arena-Farbe.

## Eigene Erzeugnisse
- Platzhalter-Meshes: `tools/art/gen_assets.py` (Auto v1, Ball), `gen_car_v2.py` (Karosserie v2), `gen_goal_net.py` (Tornetz), `gen_stadium.py` (Tribüne, Lichtmast, Bande).
- Übriger Code und alle übrigen Assets: eigenes Projekt.

## Unreal Engine
- Unterliegt den Lizenzbedingungen von Epic Games (Hinweis; kein Text kopiert).
