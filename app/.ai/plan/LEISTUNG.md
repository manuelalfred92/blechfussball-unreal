# Leistung (Strang L)

## L1 Ausgangsmessung (29.12.2026, Stand c4c335d)

Werkzeug: `tools\leistungstest.ps1` (4v4 gegen Bots, `-MaxFPS=0`, VSync aus, CSV-Profiler, Mittel der letzten 15 s; je ein Lauf).
Rechner: RTX 5090 Laptop (Treiber 621.47), Core Ultra 9 275HX, Netzteil, Energieschema "Ausbalanciert", `llama-server` beendet (2,9 GB VRAM vorab belegt). D3D12 SM5, TSR ist das eingestellte Anti-Aliasing.
Zeiten in ms. "Draw" enthaelt hier das Warten auf die Grafikkarte (liegt gleichauf mit der Bildzeit) und ist keine reine CPU-Zeit.

### Gepacktes Spiel (Development, `dist\Perf`)
| Konfiguration | FPS | Bild | Bild P99 | Game | Draw | RHIT | GPU |
|---|---|---|---|---|---|---|---|
| 1080p | 265 | 3,77 | 4,61 | 1,39 | 3,76 | 1,23 | 3,40 |
| 1440p | 163 | 6,16 | 7,17 | 1,71 | 6,15 | 1,19 | 5,74 |
| 4K nativ | 80 | 12,49 | 13,71 | 1,88 | 12,48 | 1,29 | 12,07 |
| 4K TSR 67 % | 124 | 8,09 | 9,16 | 1,79 | 8,08 | 1,21 | 7,68 |
| 4K TSR 50 % | 156 | 6,41 | 7,43 | 1,77 | 6,41 | 1,22 | 5,95 |
| 4K nativ, Nacht | 71 | 14,10 | 15,99 | 1,93 | 14,10 | 1,39 | 13,67 |

### Editor-Lauf (`-game`)
| Konfiguration | FPS | Bild | Bild P99 | Game | Draw | RHIT | GPU |
|---|---|---|---|---|---|---|---|
| 1080p | 238 | 4,21 | 6,06 | 2,27 | 4,20 | 1,24 | 3,74 |
| 1440p | 163 | 6,15 | 7,00 | 2,31 | 6,15 | 1,28 | 5,73 |
| 4K nativ | 81 | 12,42 | 14,54 | 2,81 | 12,42 | 1,41 | 11,99 |
| 4K TSR 67 % | 120 | 8,30 | 11,09 | 3,25 | 8,30 | 1,38 | 7,84 |
| 4K TSR 50 % | 156 | 6,39 | 8,22 | 2,56 | 6,39 | 1,32 | 5,95 |
| 4K nativ, Nacht | 69 | 14,46 | 16,37 | 2,71 | 14,45 | 1,46 | 14,05 |

### Befund
- Engpass ist die Grafikkarte: GPU-Zeit liegt in allen Konfigurationen nahe an der Bildzeit (1080p 90 %, ab 1440p 93-97 %).
- CPU gepackt: Game 1,4-1,9 ms, RHIT 1,2-1,4 ms; 240 FPS (4,17 ms) scheitern daran nicht.
- E3 (1080p/60) und 4K/60 (auch nachts) werden erreicht; 4K/120 nur mit TSR (67 % liegt knapp darueber, P99 = 109 FPS); 240 FPS nur in 1080p.
- L3 (CPU-Last der Arena) lohnt nach diesen Zahlen derzeit nicht.

### Grenzen
Ein Lauf je Konfiguration, 15-s-Fenster nach ca. 25 s Spielzeit (GPU bis 53 Grad, keine Dauerlast); ruhendes Spielerauto mit Ballkamera; Linux und schwaechere Rechner nicht gemessen.

## L1 Nachmessung nach Feld-Optik (30.12.2026, Stand ae856a7 + Rasen-Fix)

Gleiches Werkzeug und gleiche Bedingungen wie oben (`tools\leistungstest.ps1`, 4v4 gegen Bots, `-MaxFPS=0`, VSync aus, CSV-Profiler, Mittel der letzten 15 s, je ein Lauf; kein Modellserver). Neu gebaut am 30.12.2026: Editor und Development-Paket (`dist\Perf`). Stand: `ae856a7` (Feld-Optik) plus der beim Messen noetige Fix in `BFGrass.cpp` (unten); Physik, Protokoll und Geometrie unveraendert.

### Gepacktes Spiel (`dist\Perf`, Development)
| Konfiguration | FPS | Bild | Bild P99 | Game | Draw | RHIT | GPU |
|---|---|---|---|---|---|---|---|
| 1080p | 238 | 4,20 | 5,00 | 1,39 | 4,20 | 1,03 | 3,82 |
| 1440p | 151,3 | 6,61 | 7,52 | 1,63 | 6,60 | 1,03 | 6,24 |
| 4K nativ | 76,9 | 13,00 | 14,46 | 1,70 | 12,99 | 1,12 | 12,62 |
| 4K TSR 67 % | 119,6 | 8,36 | 9,36 | 1,65 | 8,36 | 1,07 | 8,01 |
| 4K TSR 50 % | 149,9 | 6,67 | 7,54 | 1,64 | 6,67 | 1,06 | 6,28 |
| 4K nativ, Nacht | 70,3 | 14,22 | 15,83 | 1,72 | 14,21 | 1,17 | 13,85 |

### Editor-Lauf (`-game`)
| Konfiguration | FPS | Bild | Bild P99 | Game | Draw | RHIT | GPU |
|---|---|---|---|---|---|---|---|
| 1080p | 236,1 | 4,24 | 5,28 | 2,00 | 4,23 | 1,13 | 3,86 |
| 1440p | 150,9 | 6,63 | 8,49 | 2,59 | 6,62 | 1,16 | 6,25 |
| 4K nativ | 81,4 | 12,29 | 14,52 | 3,03 | 12,29 | 1,22 | 11,91 |
| 4K TSR 67 % | 119,9 | 8,34 | 10,02 | 2,56 | 8,33 | 1,18 | 7,97 |
| 4K TSR 50 % | 152,7 | 6,55 | 7,43 | 2,02 | 6,54 | 1,15 | 6,17 |
| 4K nativ, Nacht | 69,6 | 14,37 | 16,5 | 2,52 | 14,36 | 1,31 | 13,98 |

### Befund
- Engpass bleibt die Grafikkarte: GPU-Zeit ist 91-97 % der Bildzeit (gepackt 1080p 3,82 von 4,20 ms, 4K nativ 12,62 von 13,00 ms).
- Gegenueber L1 (vor der Feld-Optik): 1440p 163 -> 151 FPS (gepackt und Editor, -7 bis -8 %); 1080p gepackt 265 -> 238 (-10 %), Editor 238 -> 236 (gleich); 4K nativ gepackt 80 -> 77 (-4 %), Editor 81 -> 81 (gleich); 4K TSR 67 % 124/120 -> 120/120; 4K TSR 50 % 156 -> 150/153; 4K Nacht 71/69 -> 70/70.
- E3 (1080p/60) und 4K/60 (auch nachts) werden weiter erreicht. 4K/120 mit TSR 67 % liegt jetzt knapp darunter (119,6-119,9 FPS, P99 9,36-10,02 ms), mit TSR 50 % (150-153 FPS) darueber. 240 FPS in 1080p nicht mehr (236-238 FPS). L3 (CPU-Last der Arena) lohnt weiter nicht: Game-Thread 1,4-1,7 ms gepackt, 2,0-3,0 ms im Editor.
- Ein vorheriger Lauf vor dem Rasen-Fix (mit Ensure, 4K nativ abgebrochen) lieferte bei den uebrigen Konfigurationen fast dieselben Werte (1080p 235,2; 1440p 151,3; 4K TSR 67 % 121,1; TSR 50 % 151,1; Nacht 69,6) - die Abweichungen zu L1 sind also reproduzierbar, nicht Zufall eines Laufs.
- Beim Messen gefunden und behoben (`BFGrass.cpp`): den dritten `FStaticMaterial`-Parameter gibt es nur mit Editor-Daten (Spiel-Build brach beim Kompilieren ab); und das zur Laufzeit gebaute Rasenmesh setzte keine UV-Kanaele (Ensure `UVChannelData.bInitialized` in `UStaticMesh::GetUVChannelData`, im gepackten 4K-Lauf Haenger bis zur Zeitueberschreitung). Jetzt `FMeshUVChannelInfo(PatchSize)` gesetzt; danach 0 Ensures in allen Laeufen, `visregtest.ps1` PASS (41 Bilder, 0 Abweichungen).

### Grenzen
Wie oben (ein Lauf je Konfiguration, 15-s-Fenster, ruhendes Auto, Ballkamera, Linux und schwaechere Rechner nicht gemessen). Ein erster Editorlauf vor dem Fix enthielt kaltes Shader-Kompilieren (1080p 156,6 FPS) und zaehlt nicht; nach warmer Shader-Ablage 236,1 FPS.

## L4 Shader Model 6 (30.12.2026, Stand ae856a7 + Aenderungen)

Konfiguration: `DefaultEngine.ini` setzt fuer Windows `D3D12TargetedShaderFormats=PCD3D_SM6` (SM5 entfernt); `D3D11TargetedShaderFormats=PCD3D_SM5` aus BaseEngine bleibt als Rueckfall (`-d3d11` oder automatisch, wenn D3D12/SM6 auf dem System nicht unterstuetzt wird). Zusaetzlich `r.Nanite.ProjectEnabled=False`: Unter SM6 wird Nanite sonst aktiv (Auto-Meshes tragen Nanite-Daten, ihre Materialien kein Nanite-Flag -> Warnung „missing usage flag Nanite! Default Material will be used“, und Nanite-Schatten kosteten 25-40 %).

### Gepacktes Spiel (`dist\Perf`, Development)
| Konfiguration | FPS SM5 | FPS SM6 | Delta | Bild SM6 | GPU SM6 |
|---|---|---|---|---|---|
| 1080p | 238,0 | 258,1 | +8,4 % | 3,87 | 3,45 |
| 1440p | 151,3 | 166,7 | +10,2 % | 6,00 | 5,55 |
| 4K nativ | 76,9 | 87,4 | +13,7 % | 11,44 | 11,00 |
| 4K TSR 67 % | 119,6 | 137,3 | +14,8 % | 7,28 | 6,86 |
| 4K TSR 50 % | 149,9 | 172,8 | +15,3 % | 5,79 | 5,33 |
| 4K nativ, Nacht | 70,3 | 77,8 | +10,7 % | 12,85 | 12,43 |

### Editor-Lauf (`-game`)
| Konfiguration | FPS SM5 | FPS SM6 | Delta | Bild SM6 | GPU SM6 |
|---|---|---|---|---|---|
| 1080p | 236,1 | 260,8 | +10,5 % | 3,83 | 3,41 |
| 1440p | 150,9 | 168,9 | +11,9 % | 5,92 | 5,46 |
| 4K nativ | 81,4 | 89,8 | +10,3 % | 11,13 | 10,69 |
| 4K TSR 67 % | 119,9 | 137,1 | +14,3 % | 7,30 | 6,87 |
| 4K TSR 50 % | 152,7 | 173,6 | +13,7 % | 5,76 | 5,30 |
| 4K nativ, Nacht | 69,6 | 78,7 | +13,1 % | 12,71 | 12,29 |

### Befund
- SM6 ist mit Nanite aus schneller als SM5 (+8 bis +15 %), Engpass bleibt die Grafikkarte. E3, 4K/60 (auch nachts) erreicht; 4K/120 mit TSR 67 % jetzt deutlich darueber (137 FPS); 240 FPS in 1080p mit 258 FPS knapp verfehlt.
- Zwischenlauf mit SM6 und Nanite an (Engine-Standard): GPU 25-40 % langsamer (Editor 1080p 137,7; 1440p 112,8; 4K 62,4; TSR67 99,5; TSR50 122,4; Nacht 53,1 FPS; gepackt 1080p 121,2; 1440p 110,7; 4K 69,1; TSR67 103,0; TSR50 101,2; Nacht 57,1 FPS). Ursache laut CSV: DrawCall/ShadowDepths 31 -> 209, RenderShadows (Worker) 0,10 -> 2,49 ms, RDG-Paesse 180 -> 1281; Log: Nanite-Materialwarnungen fuer Auto-Materialien. Mit `r.Nanite.ProjectEnabled=False` verschwinden Warnungen und Mehraufwand.
- Bild: Gegen die SM5-Baseline (be2617c) weichen Tag (1,12 %) und Ecke (1,18 %) knapp ueber der 1-%-Grenze ab, Nacht 0,48 %, Rest < 0,6 % (Mittel der Kanalabweichung 0,76/255; Muster: AA-/Textur-Rauschen an Kanten und Rasen, keine Strukturaenderung). G6-Baseline deshalb am 30.12.2026 unter SM6 neu aufgenommen (41 Bilder, Manifest Commit ae856a7 mit uncommitteten Quellen), Kontrolllauf PASS.
- Shipping-Geprueft (Probe-Datei, gepacktes `dist\Win64`): `RHI=D3D12 FL=SM6`; mit `-d3d11`: `RHI=D3D11 FL=SM5` (Rueckfall funktioniert).
- Grenzen: ein Lauf je Konfiguration; Grafikkarten ohne SM6 nicht physisch getestet (Rueckfall auf D3D11 SM5 nur per Schalter auf diesem Rechner und laut Engine-Auswahllogik); Linux-Ergebnis siehe PLAN.

## L8 Raytracing-Stufen (30.12.2026)

Development-Paket `dist\Perf`, je Stufe `leistungstest.ps1 -Nur "1440p,4K-nativ" -ExtraArgs "-bf.RT=<n>"` (uebrige Bedingungen wie oben):

| Stufe | 1440p FPS | 4K nativ FPS |
|---|---|---|
| AUS | 168,4 | 88,5 |
| Niedrig | 139,5 | 74,6 |
| Mittel | 139,8 | 73,5 |
| Hoch | 142,1 | 73,0 |

- AUS entspricht dem SM6-Stand ohne RT (166,7 / 87,4): mitgekochte RT-Shader kosten im AUS-Betrieb nichts.
- Hardware-Raytracing kostet ~16-17 %; die LightingMode-Stufen (0/1/2) liegen in diesem Szenario innerhalb der Messstreuung.
- Grenzen wie oben (ein Lauf je Konfiguration).

## L10 Licht und Schatten: GPU-Aufschluesselung vor Aenderungen (30.12.2026, Stand 2cb44e2 + L9-Inhalt)

Methode: `tools\leistungstest.ps1 -Label l10-gpu -Nur "1440p,4K-nativ,4K-nativ-Nacht" -ExtraArgs "-csvGpuStats"` (Editor, 15-s-Fenster, ein Lauf je Konfiguration). `-csvGpuStats` setzt `r.GPUCsvStatsEnabled=1`; der CSV-Profiler schreibt dann die GPU-Pass-Zeiten `GPU/*`. Summe der GPU-Paesse = GPUTime (Abweichung 0,02-0,10 ms). Rasen zusaetzlich per A/B-Lauf `-ExtraArgs "-bf.Rasen=0 -csvGpuStats"` (1440p, 4K nativ, Label `l10-gpu-rasen0`).

| Posten | 1440p | 4K nativ | 4K nativ, Nacht |
|---|---|---|---|
| Frame / FPS | 6,32 ms / 158,2 | 11,85 ms / 84,4 | 13,09 ms / 76,4 |
| GPUTime | 5,47 ms | 10,93 ms | 12,40 ms |
| **Schatten** (ShadowProjection + ShadowDepths) | 0,577 (10,5 %) | 1,209 (11,1 %) | 2,372 (19,1 %) |
| - ShadowProjection / ShadowDepths | 0,448 / 0,129 | 0,982 / 0,227 | 1,983 / 0,389 |
| **Licht** (Lights + RenderDeferredLighting + LightGrid) | 0,869 (15,9 %) | 1,476 (13,5 %) | 1,875 (15,1 %) |
| - Lights / RenderDeferredLighting / LightGrid | 0,691 / 0,142 / 0,036 | 1,241 / 0,182 / 0,053 | 1,594 / 0,214 / 0,067 |
| **Glas** (Translucency + TranslucentLighting) | 0,194 (3,5 %) | 0,152 (1,4 %) | 0,180 (1,5 %) |
| **Rasen** (A/B `-bf.Rasen=0`, GPUTime-Differenz) | ~0,55 (10 %) | ~0,49 (4,5 %) | nicht gemessen |
| TSR (TemporalSuperResolution) | 1,669 (30,5 %) | 3,619 (33,1 %) | 3,386 (27,3 %) |
| SSAO (SSAO + SSAOSetup) | 0,397 (7,3 %) | 1,553 (14,2 %) | 1,485 (12,0 %) |
| Basepass (davon Rasen laut A/B: 0,309 / 0,410) | 0,575 | 0,883 | 0,853 |
| Post (Postprocessing + MotionBlur + Fog) | 0,403 | 0,781 | 0,901 |
| Reflexionen (ReflectionEnvironment) | <0,01 | 0,219 | 0,260 |
| Rest (Prepass, HZB, Velocities, Unaccounted, ...) | 0,743 | 0,966 | 0,956 |

Rasen-A/B im Detail: 1440p mit Rasen 158,2 FPS / 5,47 ms GPU, ohne Rasen 171,5 FPS / 4,92 ms GPU (Basepass 0,575 -> 0,266; TSR 1,669 -> 1,377); 4K mit Rasen 84,4 FPS / 10,93 ms, ohne 87,0 FPS / 10,44 ms (Basepass 0,883 -> 0,473; TSR 3,619 -> 3,522; ShadowDepths 0,227 -> 0,162).

### Befund
- Groesster GPU-Posten ist TSR (27-33 %), danach je nach Aufloesung SSAO (7-14 %), Licht (14-16 %) und Schatten (11 % Tag, 19 % Nacht; nachts steigt ShadowProjection auf 1,98 ms, vermutlich die vier Flutlicht-Punktlichter).
- Glas ist klein (1,4-3,5 %); der Translucency-Pass enthaelt auch die Pad-Leuchtsaeulen.
- Rasen kostet ~0,5 ms GPU (1440p +8 % FPS, 4K +3 %), sichtbar im Basepass und indirekt in TSR.
- Ansatzpunkte fuer L10: Schattenwurf fuer Tore/Tribuenen/Dach erhoeht ShadowDepths/ShadowProjection (gegenfinanzieren, Aufhelllichter neu abstimmen); Lumen-Option wirkt auf Lights/RenderDeferredLighting.
- Grenzen: ein Lauf je Konfiguration; Pass-Zeiten sind Engine-Mittel aus GPU-Timestamps; Rasen nur per Differenz; die Kategorien sind Summen benannter Paesse.

### Lumen-Test (30.12.2026, nur Test, nicht uebernommen)

- Ausgangslage: `r.DynamicGlobalIlluminationMethod` ist im Projekt nicht gesetzt (Engine-Standard 0 = None), Lumen ist nur ueber `r.ReflectionMethod=1` (Lumen-Reflexionen) aktiv.
- **Lumen indirektes Licht** testweise `r.DynamicGlobalIlluminationMethod=1`: Bildschirmwarnung „Lumen is enabled, but has no ray tracing data and won't operate correctly. Either configure Lumen to use Software distance field ray tracing and enable 'Generate Mesh Distancefields' in project settings or configure Lumen to use Hardware Ray Tracing and enable 'Support Hardware Ray Tracing' in project settings." Bild sonst nahezu unveraendert (gesamt 102,6 statt 103,0).
- Mit zusaetzlich `r.GenerateMeshDistanceFields=True`: erste Laeufe „Preparing Textures / Mesh Distance Fields / Mesh Cards"; auch der warme Lauf deutlich dunkler (gesamt 84,1 statt 103,0; Feld/Mitte 107,1 statt 134,5; Nahfeld 63,6 statt 88,2 – Lumen-Skylight-Occlusion unter dem Dach) und nicht fertig vorbereitet. Fuer die handabgestimmte Ausleuchtung (Bounce/Fill/Flutlicht) kein Drop-in; nicht uebernommen.
- **Lumen-Reflexionen aus** testweise `r.ReflectionMethod=0`: Bild praktisch gleich (Tag 7,5 %, Nacht 3,9 % Pixel > 8/255 gegen `1`), sichtbar nur subtile Spiegelungen an Glas/Lack.
- **FPS-Hinweis:** Alle Laeufe ab 22:24 Uhr liefen, waehrend ein lokaler Modellserver (`llama-server`, Muse-Glimmer, 18,6 GB VRAM) aktiv war; die FPSAVG-Werte dieser Laeufe (15–64 FPS bei 4K) sind dadurch nicht mit den Vorher-Werten (74–84 FPS) vergleichbar und werden nicht gewertet. Die Bildvergleiche bleiben gueltig.
- Ergebnis: Projektstand wieder `r.ReflectionMethod=1`, kein `r.DynamicGlobalIlluminationMethod`, kein `r.GenerateMeshDistanceFields`; keine Lumen-Option im Menue (Lumen-GI bleibt aus, Lumen-Reflexionen unveraendert; damit nichts doppelt zu L8).

## G6-Bildvergleichsstand nach L10 (31.12.2026, Commit dac9c07)
- Nutzerauftrag 31.12.2026 „alle Punkte abarbeiten“: L10-Stadionlicht und die vier neuen Autos sind für die Vergleichsbasis übernommen; die manuelle Fahrabnahme durch den Nutzer bleibt offen.
- `tools\visregtest.ps1 -UpdateBaseline`: 61 Bilder in `app\.ai\grafik\baseline` (5 Stadionszenen day, night, wall, corner, post; 56 Garagenbilder: 14 Modelle × 2 Teams × hoch/quer), Lauf am 31.12.2026 12:47, Commit `dac9c07`, 0 uncommittete Dateien unter Source/Content. Vorherige Baseline: 45 Bilder; Abweichungen damals wegen L10-Licht, Garagenlicht und neuer Autos erwartet.
- Kontrolllauf `tools\visregtest.ps1 -SkipBuild`: „VISREG PASS (61 Bilder, 0 Abweichungen; Baseline dac9c07 vom 2026-12-31 12:47)“.
- Die Bildraten-Nachmessung nach L10 ist noch offen. Release v0.1.9-alpha enthält diesen Stand (Commit `dac9c07`, Tag `v0.1.9-alpha`).

## Bildrate nach L10 (31.12.2026, Commit 96ad553, Modellserver entladen)
- Methode wie bei der GPU-Aufschluesselung: `tools\leistungstest.ps1 -Label l10-nachher -Nur "1440p,4K-nativ,4K-nativ-Nacht" -ExtraArgs "-csvGpuStats"`, danach zur Streuung ein zweiter Lauf mit Label `l10-nachher-wdh` (Editor, 15-s-Fenster, je ein Lauf). `llama-server` war beendet, kein Editor/Spiel lief.

| Konfiguration | Vorher (30.12.) | Nachher Lauf 1 | Nachher Lauf 2 | GPU ms vorher / Lauf 1 / Lauf 2 |
|---|---|---|---|---|
| 1440p | 158,2 FPS / 6,32 ms | 154,3 FPS / 6,48 ms | 163,3 FPS / 6,12 ms | 5,47 / 5,72 / 5,40 |
| 4K nativ | 84,4 FPS / 11,85 ms | 81,9 FPS / 12,20 ms | 86,7 FPS / 11,53 ms | 10,93 / 11,37 / 10,92 |
| 4K nativ, Nacht | 76,4 FPS / 13,09 ms | 71,5 FPS / 13,99 ms | 77,5 FPS / 12,91 ms | 12,40 / 13,16 / 12,27 |

- Befund: kein systematischer Leistungsrueckgang durch L10. Die beiden Nachher-Laeufe streuen um bis zu 5,6 % FPS (1440p 154,3 zu 163,3), mehr als der Abstand zum Vorher-Wert; der Nacht-Mittelwert 74,5 FPS liegt 2,5 % unter 76,4. Die Bildzeiten folgen demselben Muster (1440p 6,48/6,12 zu 6,32 ms, 4K 12,20/11,53 zu 11,85 ms, Nacht 13,99/12,91 zu 13,09 ms).
- Grenzen: je ein Lauf vor und zwei nach der Aenderung, nur Editor (kein gepacktes Paket), Nachher-Stand enthaelt neben L10 auch Hitbox-Klassen je Auto und die vier neu gebauten Autos (Nanite aus); der Lauf ist daher kein isolierter L10-Vergleich. Der frueher notierte FPS-Hinweis mit `llama-server` bleibt fuer jene Laeufe gueltig.

## Abschluss 31.12.2026
- Nutzer hat die vier neuen Autos (Mammut, Bueffel, Elch, Skorpion) abgenommen; die manuelle Fahrabnahme ist erledigt. Linux-Desktop-Lauf bleibt ausgelassen, Hardware ohne SM6/RT nicht physisch geprueft.
