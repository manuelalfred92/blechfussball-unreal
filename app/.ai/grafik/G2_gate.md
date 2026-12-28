# G2 Gate - Licht und Himmel (in plan\GRAFIK.md als G4 gefuehrt)

- Datum: 2026-12-28
- Ergebnis: umgesetzt und technisch geprueft; **Sichtabnahme Nutzer 28.12.2026: „passt, weiter“ – G2 fertig**
- Hinweis: FPS indikativ (STRATA lief waehrend der Messung, Modell nicht entladen); Physik/Protokoll unveraendert.

## Umsetzung

- **HDRI-Himmel:** Poly Haven CC0 „Kloppenheim 05 (Pure Sky)" (Greg Zaal / Jarod Guest), 2K-Radiance-HDR (`tools\art\out\g2_sky\kloppenheim_05_puresky_2k.hdr`, 2048x1024, 3.966.045 B); Download `tools\art\fetch_g2_sky.ps1`; Urheber/Lizenz in `CREDITS.md`, Katalog `.ai\plan\ASSETS.md`.
- **UE-Import** `tools\ue\import_g2_sky.py` (headless, Exit 0): `/Game/Arena/Textures/T_SkyHDRI` (TextureCube, uasset 1.806.654 B) + `/Game/Arena/Materials/M_BFSky` (UNLIT, TwoSided; Emissive = SkyCube(-CameraVectorWS) × Intensity; Parameter `SkyCube`, `Intensity` 1,0).
- **`BFArena.cpp`:**
  - Himmelsflaeche (Box Z=3400 ueber der Arena) nutzt `M_BFSky` mit `T_SkyHDRI` (Skybox-Abtastung in Blickrichtung); Fallback bleibt die bisherige HDR-Tuerkis-Flaeche. Log `G2: Himmel HDRI (T_SkyHDRI da, M_BFSky da)`.
  - SkyLight: `SourceType = SLS_SpecifiedCubemap`, `Cubemap = T_SkyHDRI`, Intensity 1,0, LightColor weiss, untere Halbkugel `LowerHemisphereColor (0,20/0,26/0,16)` → HDRI liefert Umgebungslicht UND Reflexionen fuer Metall/Glas (vorher: Szene-Aufnahme, Intensity 1,6; Fallback unveraendert).
  - Licht-Warnung: Sun `SetForwardShadingPriority(1)`, Bounce/Fill `0`. Vorher hatten vier Directional Lights dieselbe Prioritaet → gelbe Engine-Warnung „Multiple directional lights are competing…" (Befund G0). In den neuen Autoshots nicht mehr sichtbar.
  - Nebel: `AExponentialHeightFog` (Movable), Dichte 0,0025, HeightFalloff 0,25, StartDistance 1500, FogMaxOpacity 0,30, Inscattering (0,36/0,50/0,66), DirectionalInscattering (1,0/0,94/0,84), StartDistance 2500.
  - PostProcess unveraendert: Bloom 0,20 / Threshold 1,3, feste Belichtung EV100 1,5 (Min=Max), Tonemapping Engine-Default; bestehende 4 Punktlichter (8000, Radius 6000, warm) unveraendert.
- Keine Aenderung an Physik, Protokoll, Hitbox, Sicht-Skalen.

### Feinschliff 28.12.2026 (Runde 2)

- Himmel-Intensity 1,12 (vorher 1,0), SkyLight-Intensity 1,25 (vorher 1,0) - Innenraum wieder etwas heller.
- 4 vorhandene Punktlichter als Stadion-Flutlicht: Intensity 10.000 (vorher 8.000), AttenuationRadius 6.500 (vorher 6.000), Farbe kuehl-weiss (0,93/0,96/1,0) statt warm (1,0/0,95/0,85).
- PostProcess: BloomIntensity 0,28 (vorher 0,20), BloomThreshold 1,3; ToneCurveAmount 1,0 explizit; ColorSaturation 1,06; ColorContrast 1,04; VignetteIntensity 0,25; feste Belichtung EV100 1,5 / Bias 0 unveraendert.

## Messung vorher/nachher

| | Log | FPSAVG | Bilder |
|---|---|---|---|
| vorher | P12k-Autoshot (G1d-Stand, Tuerkis-Himmel) | 112,49 (andere Systemlast) | `.ai\grafik\G2_before_kickoff.png`, `G2_before_drive.png` (Kopien von `P12k_*`) |
| G2 Runde 1 | `.ai\grafik\G2_autoshot.log` | 147,12 / 147,56 | (durch Runde 2 ersetzt) |
| G2 Runde 2 (final) | `.ai\grafik\G2_autoshot.log` | 135,10 / 135,17 | `.ai\grafik\G2_after_kickoff.png`, `G2_after_drive.png` |

Autoshot Exit 0 (alle Laeufe). Hinweis FPS: Messung nur indikativ (STRATA aktiv, 20,7 von 24,5 GB VRAM belegt, weitere Hintergrundlast); frueherer Vergleichslauf P12j 147,07. Runde 2 liegt bei 135 FPS und damit weiter deutlich ueber dem Ziel 60 FPS; ob die Differenz zu Runde 1 (Lichtradius/Bloom/Post) oder der Systemlast zuzurechnen ist, ist nicht isoliert gemessen. Erster G2-Lauf: Kickoff-Bild noch waehrend „Preparing Shaders (2)" (Himmel schwarz); danach sauber. HDRI-Vorschau: `.ai\grafik\G2_sky_hdri_preview.png`.

## Pruefungen

- `tools\physiktest.ps1`: Build Succeeded, **78/78 Tests**, 31 Messwerte unveraendert, PHYSIKTEST PASS
- `tools\art\assetgate.ps1`: ASSETGATE OK (Exit 0)
- `tools\nettest.ps1 -Port 7778`: NETTEST PASS (inkl. 3D-Nachweis und Ablehnungsgrund)
- Headless-Smoke `-game -autotrain -nullrhi -nosound`: Exit 0, Log `G2: Himmel HDRI (T_SkyHDRI da, M_BFSky da)`, `G1b: Arena-Material M_BFBase geladen (PBR: 9/9, Glas: 1)`, keine Fatal/Assert
- Runde 2 (Feinschliff) erneut geprueft: `physiktest.ps1` **78/78**, 31 Messwerte unveraendert; `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0 (`G2: Himmel HDRI (T_SkyHDRI da, M_BFSky da)`).

## Offen

- Sichtabnahme des Nutzers (Himmel, Lichtstimmung, Nebel); optional danach: Metall-Metallic anheben (mit HDRI-Reflexion moeglich), Lichtfarbe/Intensitaeten feinjustieren.
