# Credits und Drittanbieter

Dieses Spiel nutzt keine Dateien des Originalspiels Rocket League.

## RocketSim
- MIT-Lizenz, Copyright (c) 2022 ZealanL.
- Commit c2baacb8f4b441dd8505e63c2aeb5a1679b60b02, eingebunden unter `Source/ThirdParty/RocketSim/` (Lizenzkopie dort) und als Modul `Source/BFRocketSim/`.
- Lokale Anpassung P11-6/P11-7 (26.12.2026): `src/RLConst.h` ARENA_EXTENT_X/Y auf 1,15× (4710,4/5888 uu) fuer die 15 % groessere Arena sowie ARENA_HEIGHT auf 1,15× (2355,2 uu) fuers hoehere Arenadach; `RocketSim.lib` aus c2baacb8 + dieser Aenderung neu gebaut; Patch und Hinweis unter `Source/ThirdParty/RocketSim/patches/` bzw. `README.md`.
- Hinweis des Autors in der README: Vom Verkauf eines spielbaren Rocket-League-Klons wird abgeraten; vor einer Veröffentlichung erneut prüfen.

## Nutzer-Auto (Mint, CC0 1.0)

- Auto-Modell `mint-drivable-low-poly-blue-car.glb` (GLB-`asset.copyright` = „CC0 1.0", Generator „Mint, mint.gg") und die ZIP-Variante `low-poly-blue-car-obj.zip` (`.obj`/`.mtl`/`diffuse.jpg`), bereitgestellt durch den Nutzer.
- Eingebaut als Sichtmodell über `tools/art/convert_car_user.py` → `tools/art/out/bf_car_user.obj` (0,5×-Maßstab, Gruppen `body`/`wheel_*`); die eingebettete Fallback-Kopie liegt in `Source/Blechfussball/BFCarUserData.h`. Keine Physik-/Hitbox-Änderung.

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
