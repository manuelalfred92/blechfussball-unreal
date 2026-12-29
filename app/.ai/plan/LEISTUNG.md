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
