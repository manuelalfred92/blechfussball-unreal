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
