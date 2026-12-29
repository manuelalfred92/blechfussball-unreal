 Grafik-Pakete (erst nach P9)

Regeln und Status: `../PLAN.md`.

## Vorhandene Mittel
- Laptop: RTX 5090 Laptop, 63 GB RAM, Unreal 5.9, KI-Agenten.
- Kein 3D-Grafiker. Ziel ist ein sauberes, glaubwürdiges Stadion, keine AAA-Optik.
- Texturen und HDRIs: **CC0** von Poly Haven und ambientCG.
- Modelle: eigene (Blender, kostenlos, auch per Python-Skript erzeugbar; das Skript-Tooling ist bereits bewiesen, siehe Tooling-Hinweis unten; Blender selbst noch zu prüfen) oder frei lizenzierte, deren Lizenz die Nutzung im Spiel erlaubt.
- Die Spielerrechner sind eventuell schwächer als der Laptop: Qualitätsstufen einplanen.
- **Tooling (geprüft 25.12.2026):** Die Generatoren und Verifizierer unter `tools\art` laufen auf dieser Maschine grün mit dem in UE 5.9 mitgelieferten Python 3.13.17 (`C:\Users\manue\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe`); das System-`python` ist ein nicht funktionierender WindowsApps-Stub und darf nicht verwendet werden. Der G6-Comparator `tools\art\compare_png.js` (Self-Test `tools\art\visreg_selftest.js` 13/13) ist Node-basiert, weil Node dort verfügbar ist, wo die Screenshots entstehen, Python aber nicht; der frühere Python-Entwurf wurde verworfen.

## Werkzeuge und Quellen (Notiz vom 25.12.2026, vom Nutzer genannt; im Projekt nicht geprüft)
- Fab-Marktplatz: kostenlose/lizenzierte Fahrzeug-, Arena- und Deko-Packs sind erlaubt, sofern die Lizenz die Nutzung im Spiel erlaubt (keine RL-Assets, keine Marken). Jede Fremddatei mit Quelle und Lizenz in `CREDITS.md`; eigene Generator-Meshes (`tools\art\`) bleiben die Grundlage.
- UE-Python-APIs (Editor-Scripting, Physik/Niagara/Material/UI): für wiederholbare Importe und Material-Iterationen in G1–G5 nutzbar machen (Editor-Python-Plugin), statt manueller Klicks.
- Editor-KI-Werkzeuge (Unreal Canvas, Unreal MCP, Unreal Assistant): optional für Blockouts/Material-Debug; kein Planbestandteil. Vor Nutzung klären, dass keine vertraulichen Inhalte an Cloud-Dienste gehen.
- Web als Zielplattform (UE 5.9 experimentell): für dieses Spiel nicht verfolgen – Ziel bleiben Windows und Linux (Host-Client über Listen-Server, direkte Verbindung).

## Regeln
- Jede Fremddatei mit Quelle und Lizenz in `CREDITS.md`.
- Kein Hochglanz-Look, keine Nachahmung von Rocket-League-Designs.
- Grafik ändert keine Physik: Messstand aus P1 bleibt nach jedem Paket grün.
- Assets möglichst per Editor-Python-Skript unter `tools/` importieren (wiederholbar, auch von einer KI ausführbar).
- **FPS-Messung nur bei beendetem STRATA**, das lokale Modell belegt sonst den Grafikspeicher.
- Je Paket Bildschirmfoto vorher/nachher und FPS notieren; der Nutzer nimmt die Optik ab.

| Paket | Status | Aufgabe | Fertig, wenn |
|---|---|---|---|
| G0 | current (Substanz erledigt 25.12.; offen: gültiger FPS-Wert ohne STRATA, Sichtabnahme der Baseline durch den Nutzer) | Screenshot des Ausgangszustands (`-autoshot`-Sonde -> `Saved\Screenshots` -> `.ai\grafik\G0_*.png`), FPS-Messung (nur gültig, wenn STRATA vorher beendet wurde), Source-/Lizenz-Gate: jede Fremddatei mit Quelle und Lizenz in `CREDITS.md`; nur CC0-Einträge (`ASSETS.md`) oder Fab-Einträge mit abgeschlossenem Lizenz-Check dürfen hinein | mindestens 2 Bilder + FPS + Gate-Report in `.ai\grafik\` und `CREDITS.md`; `physiktest.ps1` 57/57; Physik, Protokoll und visuelle Skalen unverändert. Belege 25.12.: `G0_before_2026-12-25_3.png`/`_4.png` + `G0_gate.md` (Editor-Exit 0, assetgate Exit 0), `BF FPSAVG 147.75` nur indikativ mit STRATA, Smokes `-autotrain` und `--self-test` (RocketSim) PASS |
| G1 | umgesetzt 26.12.2026 inkl. G1b (technisch geprüft; **Sichtabnahme Nutzer offen**; Belege: `../grafik/G1_gate.md`) | Material-Pass: eigene Master-Materialien + Texturen (`tools\art\out`, `ASSETS.md`): Spielfeld mit Streifen und Linien, Metall-Torrahmen, Wand-/Deckenmaterial; Importauflösung je Bild wählen; **G1b:** CC0-PBR (Grass002/Metal032/Concrete037 2K, Normal+Rauheit), transluzente Glaswände `M_ArenaGlass`, dahinter sichtbare Tribünen mit Sitzblöcken | kein Arena-Element nutzt mehr `BasicShapeMaterial`; Bild + FPS vorher/nachher; Lizenzen eingetragen |
| G2 | offen | Auto-Body v2 (`gen_car_v2.py` -> `tools\art\out\bf_car_v2.obj`) + Räder-Mesh als Fahrzeug-Optik; Raddrehung und Teamfarben erhalten; `CarVisualScale*` unverändert | weiterhin fahrbar, Räder korrekt, Hitbox/Debug-Ansicht weiter korrekt |
| G3 | umgesetzt 28.12.2026 (Sichtabnahme Nutzer offen; Beleg `../grafik/G3_gate.md`) | Stadionmöbel: Tribüne, Flutlicht (`gen_stadium.py`), Tornetz (`gen_goal_net.py`); Deko ohne Gameplay-Kollision | Bild vorher/nachher; nettest + physiktest PASS |
| G4 | fertig 28.12.2026 (in PLAN.md als G2 geführt; Nutzerabnahme 28.12.2026 „passt, weiter“) | Beleuchtung/Atmosphäre/Post: Flutlichter, HDRI oder Verlaufshimmel, Nebel, Tonemapping, feste Belichtung; Befund G0: gelbe Engine-Warnung „Multiple directional lights are competing…“ oben links beseitigen | Ball + Teamfarben aus jeder Kamerapose sichtbar; FPS |
| G5 | fertig 29.12.2026 (HUD-/Menü-Art; Nutzerabnahme "passt erstmal"; Beleg `../grafik/G5_gate.md`) | HUD-/Menü-Art; FX (Boost-Flamme, Überschall-Spur, Toreffekt, Wandstaub) optional, nur auf Nutzerwunsch | UI lesbar; FX-Kosten dokumentiert: keine FX umgesetzt (nur auf Nutzerwunsch), daher keine Mehrkosten |
| G6 | Werkzeug fertig 29.12.2026, Baseline offen (wartet auf Sichtabnahme G1/G3/G4) | Visuelle Regression: gegen die abgenommene G1–G4-Baseline höchstens 1 % der Pixel mit Kanaldifferenz >8/255 | `tools\visregtest.ps1` PASS; physiktest 57/57; Protokoll unverändert |

Mapping zur älteren Tabelle: altes G2 (Beleuchtung) -> neues G4; altes G3 (Arena-Optik) -> neues G3; altes G4 (Auto-/Ballmodell) -> neues G2; altes G5 (FX) Teil des neuen G5; altes G6 (Stadion/Qualitätsstufen) -> neues G3/G5 plus die G6-Abnahmekriterien.

Ergänzungen (nicht Pflicht, in G0 entschieden): Fab-Packs nur mit abgeschlossenem Lizenzregister je Pack (Hersteller, Produkt, Version, Quell-URL, Lizenz, Weiterverwendungsrecht, Attribution, technische Einschränkungen); UE-Python-Skripte unter `tools\ue\` für reproduzierbare Importe und Material-Iterationen; Editor-KI-Experimente sind kein Teil des Release-Plans und nie eine Laufzeitabhängigkeit. Fab ist nie eine Physik-Schnittstelle und nie eine Datenquelle für Arena/Auto; die Generatoren unter `tools\art\` bleiben die Grundlage.

Rollback je Paket: keine Änderungen an `BFSim`/`BFRocketSim`/`BFPhysicsRocketSim`/`BFNet*`; `CarVisualScale*`/`BallVisualScale` unverändert; nach jedem Paket `physiktest.ps1` PASS + nettest + Smoke.
