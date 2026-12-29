# G5 – HUD-/Menü-Art (29.12.2026)

Status: umgesetzt; **Sichtabnahme Nutzer offen**. FX: nicht umgesetzt (laut `GRAFIK.md` nur auf Nutzerwunsch) – damit keine zusätzlichen FX-Kosten.

## Umfang
- Reine Optik; keine Änderungen an Spiel-, Physik-, Netz- oder Einstellungslogik, keine neuen Assets.
- Neu: `app/Source/Blechfussball/BFUiStyle.h` – gemeinsame Palette (Marineblau, Cyan, Bernstein), abgerundete Platten `PanelBrush` mit feiner Cyan-Kante, `ButtonStyle` (dunkelblau, Hover heller + Cyan-Kante, gedrückt bernsteinfarben, deaktiviert gedimmt) und `Shadow` für Text.
- `BFMenuWidget.cpp`: Panels als abgerundete Platten (Radius 14, Padding 28/24), alle Buttons aus `MakeButton` im neuen Stil, Schatten auf Panel-Texten (Kopfzeilen/Labels).
- `BFBFHudWidget.cpp`: HUD-Panels abgerundet (Radius 10, Deckung 0,80), Textschatten auf allen HUD-Texten (bessere Lesbarkeit auf hellem Rasen/Himmel).
- Edit-Felder (z. B. Spielername) und Slider behalten das Standard-Aussehen des Themes.

## Vorher/Nachher
- Menü: `G5_before_menu.png` (2400×1350) → `G5_after_menu.png` (1600×900; PrintWindow-Aufnahme des Clientbereichs)
- HUD: `G5_before_hud_kickoff.png` / `G5_after_hud_kickoff.png`, `G5_before_hud_drive.png` / `G5_after_hud_drive.png` (1707×1067, `-autoshot -physics=rocketsim`)

## Messung / Prüfung
- `BF FPSAVG` im Editor-Autoshot: 232,77 vorher, 218,92 nachher (indikativ; parallel lief eine andere Sitzung, kein STRATA-Ausschluss).
- `tools\physiktest.ps1`: 89/89 Tests, 31 Messwerte unverändert.
- `tools\art\assetgate.ps1`: OK (keine neuen Assets).
- Build Succeeded.

## Offen
- Sichtabnahme durch den Nutzer (Menü und HUD im Spiel).
- FX (Boost-Flamme, Überschall-Spur, Toreffekt, Wandstaub) optional – nur auf Nutzerwunsch.
- G1/G3-Sichtabnahme weiterhin offen; Edit-Boxen/Slider noch im Standard-Look.
