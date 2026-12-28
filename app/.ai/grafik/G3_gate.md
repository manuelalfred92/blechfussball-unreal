# G3 Gate - Arena-Optik (Stadionmoebel: Tornetz, Flutlicht)

- Datum: 2026-12-28
- Ergebnis: umgesetzt und technisch geprueft; **Sichtabnahme durch den Nutzer offen**
- Hinweis: FPS indikativ (STRATA aktiv, Modell nicht entladen); Physik/Protokoll unveraendert.

## Nachtrag 12 28.12.2026 - Nutzerfeedback: „es gibt immer noch verschiedene Ebenen“ (Bild Mittelkreis)

Nutzerbild: Mittelkreis-Ring erhaben, Mittelkreis-Gruen (Top 10) und Punkt (Top 13) ueber dem Ring (Top 8,0), Team-Fuellung 5,2, Mahdstreifen 4,0 - **die Mittellinie verschwand unter der Kreis-Gruenflaeche**, sichtbare Stufen ueberall. Die Hoehen-Staffelei (Nachtraege 9-11) war nur ein Kompromiss gegen Z-Fight.

- **Loesung: alle Bodenmarkierungen als Feldtextur auf der Bodenplatte** (eine Ebene, keine Stufen, kein Z-Fight):
  - `tools/art/gen_field_mask.ps1` erzeugt `tools/art/out/g3/T_FieldMask.png` (4096x3311, RGBA sRGB, 3 uu/px, Feld + 256 uu Saum = X +-6144, Y +-4966,4): RGB = Zielfarbe (Weiss 250, Team-Blau 39/89/173, Team-Orange 196/118/28 = sRGB der bisherigen Linearfarben), A = Deckung; enthaelt Torraum-Fuellung, Mittellinie, Rand-Stirnlinien, Torraum-Quer-/Seitenlinien, Torlinie am Tormund, teamfarbene Seitenlinien (Blau -X / Orange +X), Mittelkreis-Ring 1170..1230 und Mittelpunkt 90 (Kreisflaeche bleibt Rasen, Mittellinie laeuft durch). `T_FieldStripe.png` (Graustufen): helle Mähstreifen (5 Streifen, 1177,6 breit).
  - `tools/ue/import_g3_field.py` importiert `/Game/Arena/Textures/T_FieldMask` + `T_FieldStripe` (Clamp) und baut `/Game/Arena/Materials/M_BFField`: wie M_BFBase (Color*Tex, NormalTex, Roughness 0,96, Specular 0,06, UVTiling) plus Weltkoordinaten-Maske `UV2 = (WorldXY - FieldOrigin) * FieldScale` (Default -6144/-4966,4, 1/12288, 1/9932,8); `BaseColor = lerp(Gras*(1 + StripeBoost*Stripe.R), FieldMask.RGB, FieldMask.A)`, StripeBoost 0,1698 (Tint-Verhaeltnis 1,24/1,06).
  - `BFArena.cpp`: Bodenplatte (Top 0) erhaelt `M_BFField` (Log `G3: Feldtextur-Material auf Bodenplatte gesetzt`); die Mähstreifen-Boxen, Team-Fuellungen, alle Linien-Boxen, Mittelkreis-Cylinder und die Torlinien-Box sind entfernt. Die Torraum-Bodenplatten hinter den Torlinien bleiben normales Gras (Saum ist transparent).
  - Pads wieder flach wie Nachtrag 7 (LED-Oberkante 7,7 gross / 6,3 klein, Gehaeuse 7,0/5,5) - sie sind jetzt die einzige 3D-Lage ueber dem Rasen. Nur Optik; Physik/Kollision/Protokoll unveraendert.
- **Pruefung:** Build Succeeded; erster Autoshot zeigte „Preparing Shaders“ (grauer Platzhalter), zweiter Lauf Exit 0 (FPS 136,07), Bilder `G3_after_kickoff.png`/`G3_after_drive.png` neu: Rasen, blaue Team-Flaeche, weisse Linie und Torraum flach in einer Ebene, Pads darueber, keine Stufen. Checks siehe unten.

## Nachtrag 11 28.12.2026 - Nutzerfeedback: Pad wird von der weissen Linie ueberdeckt, alle Linien gleiche Hoehe

Nutzerfeedback (Bild + „hier passt was noch net. Ausserdem sollten alle Linien (ausser die Boost Pads) dieselbe Hoehe haben“): Der kleine Pad bei (4876, 0) liegt auf der weissen Torraum-Querlinie (X 4858..4918); nach Nachtrag 9 lagen die Torraum-/Rand-Stirn-/Torlinien mit Oberkante 9,0 **ueber** dem Pad (6,3), die Linie schnitt den Pad. Ausserdem waren die Linien unterschiedlich hoch (Mittellinie/Team-Seitenlinien 5,5, Torraum-Linien 9,0, Mittelkreis 7..13).

- **Alle Linien auf derselben Hoehe:** Mittellinie, Team-Seitenlinien, Rand-Stirnlinien, Torraum-Quer-/Seitenlinien, Torlinie am Tormund und der weisse Mittelkreis-Ring jetzt **Z = 6,5 (Oberkante 8,0)**; vorher 4,0/7,5/5,5. Abstand zur Team-Fuellung (Oberkante 5,2) = 2,8 uu, ueber dem Mahdstreifen (4,0) = 4,0 uu. (Team-Fuellung bleibt darunter, sonst droht wieder Z-Fight wie in Nachtrag 9; Mittelkreis-Gruenscheibe 6..10 und Mittelpunkt 9..13 bleiben darueber.)
- **Pads darueber:** gross Gehaeuse 0..10,8 / LED 10,6..12,2; klein Gehaeuse 0..8,4 / LED 8,3..9,7. LED-Oberkante liegt damit 1,7 (klein) bzw. 4,2 uu (gross) ueber den Linien (8,0). Pads bleiben nur Optik; die Ueberlappung mit der Torraumlinie selbst ist eine Folge der +15-%-Arena (Pad 4876 vs. Linie 4888; in RL Abstand 120) und verschwindet mit dem Originalmass.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 141,09), Bilder `G3_after_kickoff.png` (Pad ueber der weissen Linie), `G3_after_drive.png` neu. Checks siehe unten.

## Nachtrag 10 28.12.2026 - Video 2: Flackern ist der Mittelkreis (Z-Fight), Video-Analysewerkzeuge

- **Analyse Video 2** (3836x2152, 308 Frames, 30 fps): Frames ueber Blender-VSE exportiert (960 breit + 3 Full-Res-Frames), Frame-Diff, Zeilen- und Blockprofil. Hotspot nur im Band y_top 1086..1119 ueber die Breite des Mittelkreises. Ursache: Mittelkreis-Aufbau - die weisse Aussenscheibe (Radius 1230) hatte Oberkante 4,5, nur 0,5 uu ueber dem Mahdstreifen (Oberkante 4,0); der weisse Mittelpunkt (Oberkante 6,0) war exakt deckungsgleich mit der inneren Gruenscheibe (Oberkante 6,0) -> Z-Fight beim flachen Blick ueber das Feld.
- **Fix `BFArena.cpp`:** Mittelkreis gestaffelt angehoben - weisser Ring 4..7 (Zentrum 5,5, Hoehe 3), innere Gruenscheibe 6..10 (Zentrum 8, Hoehe 4), Mittelpunkt 9..13 (Zentrum 11, Hoehe 4); Abstaende 3,0/3,0. Optik von oben unveraendert. (Hinweis: Der erste Flacker-Fix aus Nachtrag 9 - Linien ueber der Team-Flaeche - blieb bestehen.)
- **Werkzeuge fuer Video-Analyse:** Blender VSE zum Frame-Export (`sequence_editor.strips.new_movie` -> PNG-Sequenz), numpy fuer Frame-Diffs/Flacker-Heatmaps (hier genutzt); Standardwerkzeuge waeren ffmpeg/ffprobe (nicht installiert; `tblend`, `framemd5`, Kontaktboegen); Kontaktbogen hier ueber PowerShell/System.Drawing.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 147,66), Bilder `G3_after_kickoff.png`, `G3_after_drive.png` neu. Checks siehe unten.

## Nachtrag 9 28.12.2026 - Nutzerfeedback: Flackern im Video (weisse Linien auf Team-Flaeche), LED-Band im Torrahmen

Nutzerfeedback: „siehst du das flackern? [Video] Und setze ein LED Band in den jeweiligen Torrahmen mit der jeweiligen Farbe".

- **Flackern (Video-Analyse):** 400 Frames des Videos (3838x2090, 30 fps, Blender VSE -> PNG) frame-weise differenziert. Statische Kamera; das Flackern sitzt als duenne horizontale Streifen auf den weissen Linien, die ueber die eingefaerbte Torraum-Flaeche laufen (Torraum-Linien, Torlinie, Rand-Stirnlinien) - im Vordergrund auch auf der Rand-Stirnlinie ueber der blauen Flaeche. Ursache: Tiefenstreit (Z-Fight) - Linien-Oberkante 5,5 vs. Fuellung 4,8 = nur 0,7 uu Abstand, aus ~40-50 m im flachen Winkel zu wenig. (Die pulsierenden Pad-Saeulen erscheinen im Diff schwach mit - gewollter Puls, kein Fehler.)
  - Fix: Fuellung angehoben auf Oberkante 5,2 (Zentrum 2,6, Hoehe 5,2; Abstand zum Mahdstreifen 4,0 = 1,2 uu); die betroffenen weissen Linien (Torraum-Quer-/Seitenlinien, Torlinie am Tormund, beide Rand-Stirnlinien) auf Z = 7,5 (Oberkante 9,0) -> Abstand zur Fuellung 3,8 uu. Uebrige Linien (Mittellinie, Mittelkreis, Rand-Seitenlinien) unveraendert.
- **LED-Band im Torrahmen (teamfarben):** `BuildGoalFrameLedMesh()` in `BFArena.cpp`: 22 uu breites Band (Offset 30..52 von der Rahmen-Innenkante) entlang derselben abgerundeten Kontur, 1,5 uu vor der Rahmenfront (lokal X = -21,5); Actor `BFArenaGoalFrameMeshLedP/M` mit M_BFBase/Glow, Farben Orange +X (1,80/0,50/0,02) bzw. Blau -X (0,10/0,40/2,00) - leuchtet wie die Pad-LEDs (Bloom).
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 145,70), Bilder `G3_after_kickoff.png`, `G3_after_drive.png` und Zoom `G3_goal_crop.png` neu (oranges LED-Band im Rahmen). Checks siehe unten.

## Nachtrag 8 28.12.2026 - Fehlerbericht: Pad wurde bei 100 Boost eingesammelt (Leuchten aus)

- **Ursache:** RocketSim `BoostPad::_PostTickUpdate` sammelte ohne Boost-Pruefung ein (auch bei 100 Boost); der Legacy-Messstand `FBFSim::StepPads` hat `if (C.Boost >= BoostMax) continue;` korrekt.
- **Fix:** RocketSim-Patch `P12l_BoostPad_fullboost.patch` (`src/Sim/BoostPad/BoostPad.cpp`: Pickup nur bei `boost < RLConst::BOOST_MAX`, sonst bleibt der Pad aktiv); `tools\build_rocketsim.ps1` prueft `BF-Patch P12l` und hat die Lib neu gebaut (BFRocketSim.dll neu gelinkt).
- **Test** `Blechfussball.Match.PadPickup` erweitert: 100 Boost -> `Ereignisse=0, Pad-aktiv=ja`; 33 Boost -> `Ereignisse=1, Boost=100, Pad-aktiv=nein`.
- **Pruefung:** `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `assetgate.ps1` OK; `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0. Detail `plan\PHYSIK.md` P12l.

## Nachtrag 7 28.12.2026 - Nutzerfeedback: Pad-Strahlen kuerzer/glasiger, Einsammeln = Leuchten aus statt verschwinden

Nutzerfeedback: „pads leuchten zu hoch (die strahlen), sie sollten auch glasiger sein. und ich möchte beim einsammeln der boost pads nicht das sie verschwinden sondern nicht mehr leuchten".

- **Gluehsaeulen kuerzer und glasiger:** grosse Mittelsaeule Hoehe 250 -> 130, Radius R*0,95 -> R*0,88, Deckung 0,55 -> 0,30; Ecksaeulen 130 -> 65, Radius R*0,30 -> R*0,28, Deckung 0,45 -> 0,22; kleine Mittelsaeule 170 -> 95, R*0,80 -> R*0,72, Deckung 0,50 -> 0,28; Seitensaeulen 85 -> 48, R*0,28 -> R*0,24, Deckung 0,45 -> 0,20; Intensitaet 1,5 -> 1,3 (auch im Puls).
- **Einsammeln: nicht mehr verschwinden, nur nicht mehr leuchten:** neues Feld `FBFPadVisual::bGlowing`; `BFArena::SetPadVisible(FBFPadVisual&, bool)` versteckt Gehaeuse und LED-Scheiben nicht mehr, sondern setzt bei eingesammelten Pads die LED-Farben auf dunkel (Pad 0,045/0,045/0,050; Ring 0,055/0,055/0,060) und blendet nur die Gluehsaeulen aus; beim Respawn werden BaseColor/RingColor wiederhergestellt und die Saeulen eingeblendet. `PulsePads` ueberspringt dunkle Pads (`!bGlowing`) statt auf `IsHidden` zu pruefen.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 146,83), Bilder `G3_after_kickoff.png`, `G3_after_drive.png` neu (kurze, transparente Strahlen). Checks siehe unten.

## Nachtrag 6 28.12.2026 - Nutzerfeedback: Pads ueber allen Feldlagen, Leuchten wie die Referenz (Gluehsaeulen)

Nutzerfeedback: „die boost pads sollten über allen anderen lagen zu sehen sein ... [RL-Beispiele grosses/kleines Pad] Nicht nachmachen aber ich will das leuchten nachahmen".

- **Pads ueber allen Feldlagen:** LED-Oberkante angehoben (gross: Gehaeuse 0..7, LED 6,1..7,7; klein: Gehaeuse 0..5,5, LED 4,9..6,3) - damit ueber den weissen Linien (top 5,5), der Torraum-Fuellung (4,8), dem Mittelkreis (top 6,0) und den Mahdstreifen (4,0); die weisse Seitenlinie schneidet den grossen Pad nicht mehr.
- **Gluehen wie die Referenz (ohne Nachbau):** neues Material `/Game/Arena/Materials/M_BFPadGlow` (`tools\ue\import_g3_padglow.py`): TRANSLUCENT, UNLIT, TwoSided; Emissive = Color (1,0/0,32/0,02) x Intensity; Opacity = Opacity x saturate(1 - WorldZ/Height)^2 (blendet nach oben aus). Darueber transparente Zylinder-Saeulen vom Boden (`PadGlowColumn` in `BFArena.cpp`, Engine-Zylinder, NoCollision, CastShadow aus): gross = breite Mittelsaeule (R*0,95, Hoehe 250, Opacity 0,55) + 4 schmale Ecksaeulen (R*0,30, 130, 0,45); klein = Mittelsaeule (R*0,80, 170, 0,50) + 2 Seitensaeulen (R*0,28, 85, 0,45). `FBFPadVisual` um `GlowActors`/`GlowMat` erweitert; `SetPadVisible` blendet die Saeulen mit aus, `PulsePads` laesst die Hauptsaeule atmen (Intensity 1,5 x 0,85..1,15).
- **Nur Optik:** PadSmallRadius/PadBigRadius der Simulation unveraendert.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (2 Laeufe, FPS 139,69/139,07), Bilder `G3_after_kickoff.png`, `G3_after_drive.png` neu. Checks siehe unten.

## Nachtrag 5 28.12.2026 - Nutzerfeedback: Torrahmen in Teamfarbe, blauer Torraum sichtbar, LED-Boost-Pads

Nutzerfeedback: „der torrahmen darf auch gefärbt werden, der strafraum auf der blauen seite ist nicht blau gefärbt, die Boost pads sollen 20% kleiner sein und alle orange leuchten aber als wären orange leds eingelassen, auch sollten sie optisch flacher sein".

- **Torrahmen in Teamfarbe:** `SpawnTorMeshActor` fuer den Rahmen nutzt jetzt `FrameTint` Orange (2,30/1,10/0,10) bzw. Blau (0,30/0,80/2,30) auf M_BFBase/Metal (kraeftiger Tint, weil Metal038 den Wert sonst braun/grau daempft); FrameCol (helles Metall) fuer den Rahmen abgeloest.
- **Blauer Torraum war nicht blau - Ursache/Fix:** Die Fuellung lag mit Oberkante Z = 3 unter dem Mahdstreifen 0 (Oberkante Z = 4), der auf der -X-Seite genau ueber dem Torraum liegt (Stripe i=8 endet auf der +X-Seite bei X = 4708, dort war die Fuellung sichtbar). Jetzt Oberkante Z = 4,8 (ueber den Streifen, unter den weissen Torraum-Linien mit Oberkante 5,5); Farben kraeftiger: `BlueField` (0,02/0,10/0,42), `OrangeField` (0,55/0,18/0,012) - auch fuer die Seitenlinien-Haelften.
- **Boost-Pads (nur Optik, Pad-Radien der Simulation unveraendert):** 20 % kleiner (PadBigVisualRadius 110 -> 88, PadSmallVisualRadius 62 -> 49,6), flach (Gehaeuse 5 bzw. 4 uu hoch, LED-Oberkante 5,4 bzw. 4,4 statt bisher 22 bzw. 16), alle orange: dunkles flaches Metallgehaeuse (0,16/0,17/0,19), schmaler LED-Ring (1,50/0,40/0,012) + kleine LED-Mitte (1,00/0,26/0,008) als Glow fast buendig in der Gehaeuseoberseite („eingelassene orange LEDs"). Hohe HDR-Werte (3,6/1,25/0,05) wurden unter Bloom weiss-gelb ausgewaschen -> auf 1,5/0,4 gesenkt.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 140,34), Bilder `G3_after_kickoff.png`, `G3_after_drive.png`, Zoom `G3_goal_crop.png` neu (oranger Rahmen, orange LED-Pads, blauer Torraum im Vordergrund). Checks siehe unten.

## Nachtrag 4 28.12.2026 - Nutzerfeedback: Tor-Rundungen fahrbar (Kollision), hintere Torwand getoent-durchsichtig, Team-Markierungen

Nutzerfeedback: „im tor kann man nicht die Rundungen mit auto fahren. Die hinter Torwand sollte durchsichtig sein aber mit blau bzw orange gefärbt sein. Auch auf dem Spielfeld sollte blaue und orange markierungen deutlich die jeweilige seite zeigen."

- **Kollision = Optik (Tor-Tunnel, Physikaenderung auf Nutzerwunsch):** `BFArenaGeometry.cpp` `BuildGoals()` erzeugt den Torraum jetzt als denselben abgerundeten Tunnel wie das Sichtmodell: Querschnitt Wi = GoalHalfWidth-10 = 1016,66825, Hi = GoalHeight-10 = 632,775, Eckenradius Ri = 130 (8 Segmente), X von 0 (Tormund) bis Dt = GoalDepth = 1012; Rueckwand-Rundung Rb = 100 (6 Stationen), Cap bei |X| = 6900; im geraden Ring Unterkante Z = 0 ausgelassen (Boden kommt vom Arena-Boden). Damit sind Seiten-/Dach-Rundungen, die Boden-Fugen (Boegen) und die untere Rueckwand-Rundung auch physisch vorhanden - das Auto kann sie fahren. Die alten eckigen Torraumwaende entfallen.
  - Export (RocketSim-Mesh): **5484 Dreiecke / 2922 Punkte** (vorher 4436/2356; +1048 = 2 x 524 durch 2 x 538 statt 2 x 14 Dreiecke je Tor). `RocketSim.MeshExport` aktualisiert.
  - Tests: `Arena.Dimensions` prueft Tunnel-Innenbreite/-hoehe (GoalHalfWidth-10 / GoalHeight-10); `Arena.Seams` nimmt Kanten im Torbereich aus (Tunnel ist eine eigene offene Kapsel; ausserhalb weiter jede Kante genau zweimal: 7018 unique Kanten, 0 fehlerhaft). `physiktest.ps1` **78/78**, 31 Legacy-Messwerte unveraendert; RocketSim-Wachen: P12i Tor Einfahrt maxY 6883,1 (vorher 6818,9 - Auto faehrt die hintere Rundung hoch), P12j Stirnwand-Rampe Ende BF (6005,1; 407,8; 44,0) (vorher (5991,1; -942,2; 16,8) - laeuft ueber die Seitenrundung), beide weiter gruen.
- **Hintere Torwand durchsichtig + teamfarben getoent:** `BFArenaGoalInteriorBackP/M` ist jetzt Glas (`M_ArenaGlass`) in Teamfarbe (Orange +X 1,0/0,55/0,08; Blau -X 0,10/0,45/1,0) mit Grunddeckung 0,22 (neuer Parameter `GlassOpacity` in `SpawnTorMeshActor`); Seiten/Dach weiter `BFArenaGoalInteriorGlassP/M` (GlassCol, 0,05). `Dt = GoalDepth` (6900) gilt jetzt fuer Optik und Kollision gleich.
- **Feldmarkierungen in Teamfarben:** Torraeume (1000 uu tief bis zur weissen Torraum-Linie, Breite GoalHalfWidth*2+600) gefuellt in Blau (-X) / Orange (+X), dunklere Toene (`BlueField` 0,05/0,24/0,78, `OrangeField` 0,85/0,32/0,02) damit sie unter Sonnenlicht nicht auswaschen; die langen Seitenlinien sind je Haelfte in Teamfarbe (links/-X blau, rechts/+X orange). Weiss bleiben Mittellinie, Mittelkreis, die beiden Rand-Stirnlinien, Torraum-Linien und die Torlinie am Tormund.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 142,19), Bilder `G3_after_kickoff.png`, `G3_after_drive.png`, Zoom `G3_goal_crop.png` (Tor mit getoenter Glasrueckwand). Checks siehe unten.

## Nachtrag 3 28.12.2026 - Nutzerfeedback: Torraum durchsichtig, Rueckwand unten gerundet, Torlinie, Flackern

Nutzerfeedback (mit Screenshot und eingezeichneter Graskante): „im tor die untere Kante ist nicht abgerundet. Ist die Weisse Linie die Torlinie? oder die markierte Linie (die uebrigens flackert). Bitte mache das Tor innen links, rechts und oben durchsichtig".

- **Linien-Klarstellung:** Die weisse Linie auf dem Feld ist die Spielfeld-Begrenzung (`Inset = 160 uu = 1,6 m` vor der Wand), nicht die Torlinie. Die Torlinie ist die Tormund-Ebene bei `X = ±FieldHalfLength` (die eingezeichnete Gras-/Rasenkante). Neu: weisse Torlinie am Tormund (`Box` 60 breit, `Z` 2,5..5,5, ueber die Torbreite `GoalHalfWidth*2 - 20`).
- **Flackern an der markierten Linie (Z-Fight):** Die untere Gerade des Torrahmens hatte ihre Innenflaeche exakt auf `Z = 0` (Rasenebene) -> flackerte an der Torlinie. Die untere Gerade ist entfernt (die unteren Eckbogen des Rahmens enden am Boden); die Unterkante des Torraum-Tunnels liegt jetzt auf `Z = -3` (unter dem Rasen), die Boegen schneiden den Rasen steil -> kein Z-Fight.
- **Torraum links/rechts/oben durchsichtig:** `BuildGoalInteriorMeshes(OutGlass, OutSolid)` (ersetzt `BuildGoalInteriorMesh`): Ring 0 (X 40..910, Seiten/Dach/Bodenboegen) -> `BFArenaGoalInteriorGlassP/M` mit `M_ArenaGlass` (`GlassCol`, Opacity 0,05, Fresnel; durchsichtig). Die vier alten Torraum-Boxen sind entfernt.
- **Rueckwand abgerundet (auch unten):** Ringe 1..6 + Cap (`BFArenaGoalInteriorBackP/M`, Teamfarbe Orange +X / Blau -X) laufen ueber `Rb = 100` ein; dabei rueckt die gesamte Kontur ein - auch die Unterkante steigt um `Rb` an (Viertelrunde in den Rasen). Cap-Unterkante `Z = 97`, untere Eckenradius 30, `Zb = -3 + Off`. Damit ist die Rueckwand in allen vier Ecken gerundet.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 143,93); Bilder `G3_after_kickoff.png`, `G3_after_drive.png`, `G3_goal_crop.png` neu. Checks siehe unten.

## Nachtrag 2 28.12.2026 - Nutzerfeedback: grauer Balken im Tor weg, Torraum innen abgerundet

Nutzerfeedback (mit Screenshot): „immer noch balken, innendrin nicht abgerundet".

- **Ursache „Balken im Tor":** Die unterste Tribuenenreihe (Tier 0) an den Stirnwaenden (`XPos = ±(FieldHalfLength + 700) = ±6588`, Betonblock 500 tief x 10620 breit x 260 hoch -> X 6338..6838, Z 290..550, Y ±5310) durchquerte den Torraum (X 5888..6950, |Y| <= 1076,7); ihre Sitzbloecke (Z 550..586) ragten oben heraus. Der Block hing schon immer dort, wurde aber erst ohne Netz/Rahmenbalken richtig sichtbar.
  - Fix `BFArena.cpp`: Tier 0 der Stirnseiten in zwei Bloecke links/rechts vom Tor geteilt (`|Y|` von GoalHalfWidth+100 = 1126,67 bis FieldHalfWidth+600 = 5310,4); Sitzbloecke mit Ueberdeckung des Korridors und Zuschauerpunkte mit `|Y| < GoalHalfWidth+120` (1146,67) auf Tier 0 weggelassen. Tier 1-3 unveraendert (beginnen bei X 6988, hinter der Torrueckwand 6950).
- **Torraum innen abgerundet:** `BuildGoalInteriorMesh()` erzeugt je Tor einen Tunnel mit abgerundetem Rechteck-Querschnitt (Wi = GoalHalfWidth-10 = 1016,67, Hi = GoalHeight-10 = 632,78, Eckenradius Ri = 130, 8 Segmente = deckungsgleich mit der Rahmen-Innenkante). Verlauf: Start bei X = 40 (Rueckseite des Rahmens, kein Ueberlapp), gerade bis GoalDepth-2-100, dann ueber eine Viertelrunde (Rb = 100, 6 Stationen) in die Rueckwand (Cap bei X = GoalDepth-2 = 1010, Normale -X). Normalen zeigen ins Tunnelinnere; unten offen (Boden bleibt Rasen); die alten 4 Torraum-Boxen bleiben als Aussenhaut/dicht. Teamfarbe wie bisher (Orange +X, Blau -X), Material M_BFBase/Plain.
- `CreateGoalFrameActor()` verallgemeinert zu `SpawnTorMeshActor()` (Rahmen: Metal/FrameCol, Innenraum: Plain/Teamfarbe); Aufraeum-Praefix `BFArenaGoalInterior` ergaenzt.
- **Pruefung:** Build Succeeded; Autoshot Exit 0 (FPS 144,38); Bilder `G3_after_kickoff.png`, `G3_after_drive.png` und Zoom `G3_goal_crop.png` neu: im Tor kein grauer Balken/keine Sitzbloecke mehr, Innenkanten oben/Seiten rund (goldener Tunnel). Checks siehe unten.

## Nachtrag 28.12.2026 - Nutzerfeedback: Netz/Balken raus, Torrahmen abgerundet

Nutzerfeedback: „balken im Tor stört und das netz flackert extrem -> weglassen. Das tor könnte in allen ecken abgerundet sein".

- **Netz verworfen/entfernt:** Masken-Mesh `BFArenaGoalNetMeshP/M`, Material `M_BFNet` (`Content\Arena\Materials\M_BFNet.uasset`), `Source\Blechfussball\BFGoalNetData.h`, `tools\ue\import_g3_net.py`, `tools\ue\gen_goal_net_embedded.ps1` und die alten Balken-Netzlinien sind wieder entfernt; `tools\art\gen_goal_net.py`, `verify_goal_net.py` und `out\bf_goal_net.*` auf den Stand vor G3 zurueckgerollt. Ursache Flackern: 1,5-cm-Maskenfaeden (12,5-cm-Maschen) sind auf Distanz subpixel und flimmern/TAA-flackern stark.
- **Abgerundeter Torrahmen (ersetzt die 3 Balken):** `BFArena.cpp`: `BuildGoalFrameMesh()` + `CreateGoalFrameActor()` erzeugt je Tor ein ProceduralMesh-Band in der Torlinien-Ebene (Tiefe 60, Feldseite lokal X = -20..+40): lichte Innenmasse Wi = GoalHalfWidth - 10 = 1016,67, Hi = GoalHeight - 10 = 632,78; innerer Eckenradius 130, Bandbreite 90 (aussen Ro 220) -> in allen vier Ecken abgerundet, die unteren Ecken laufen in den Boden. Das Band deckt die Eckluecken der rechteckigen Wandoeffnung ab (Wand-Ecke |Y| = 1026,67, Z = 642,78 liegt innerhalb Ro). Material M_BFBase/Metal mit FrameCol wie die frueheren Balken (Pixeltest Post-Farbe vorher (83,94,103) ~ nachher (82,96,101)); NoCollision, CastShadow aus; Actor-Namen `BFArenaGoalFrameMeshP/M` (werden bei erneutem Build() mit aufgeraeumt).
- **Unveraendert:** Torraum-Wand in Teamfarbe, Kollision/Physik (rechteckige Oeffnung bleibt), Flutlicht-Baenke, Tribuenen.
- **Pruefung Nachtrag:** Build Succeeded; Autoshot Exit 0 (FPS 145,04); Bilder `G3_after_kickoff.png`, `G3_after_drive.png` und `G3_goal_crop.png` neu (kein Netz/Balken, Rahmen gerundet). Checks siehe unten.

## Umsetzung (erster Stand - Netzteile durch den Nachtrag oben verworfen)

- **Tornetz-Mesh:** `tools\art\gen_goal_net.py` v2 auf die Arena-Masse (P11-6 x1,15: `GoalHalfWidth` 1026,66825, `GoalHeight` 642,775, `GoalDepth` 1012). Die Panel-Ebenen sind um `BULGE = 30` nach innen gerueckt und woelben sich nach aussen bis genau an die Torraum-Grenzen; Raster 50 cm (nur fuer die Woelbung), UV = Rasterzelle (i, j). Ausgabe `tools\art\out\bf_goal_net.obj`: 1.940 Punkte, 3.520 Dreiecke; `tools\art\verify_goal_net.py` alle Checks OK (bbox X 0..1012, Y +-1026,668, Z 0..642,775). Eingebettete Fallback-Kopie `Source\Blechfussball\BFGoalNetData.h` (`tools\ue\gen_goal_net_embedded.ps1`).
- **Material `M_BFNet`** (`tools\ue\import_g3_net.py` → `/Game/Arena/Materials/M_BFNet`): BLEND_MASKED, TwoSided, DefaultLit; BaseColor = Color (0,80/0,82/0,85), Roughness 0,55, Specular 0,35. OpacityMask prozedural ohne Textur: TexCoord × Tiles (4,0) → Frac → |x−0,5| je Kanal → Max → `saturate((m − (0,5 − Thread)) × Sharpness)` mit Thread 0,06, Sharpness 60 → Faden an den Zellraendern, Loch in der Zelle (≈ 12,5-cm-Maschen).
- **`BFArena.cpp`:**
  - `CreateGoalNetActor()` (OBJ-Lader mit `v/vt`, ProceduralMesh-Sektion, Normale aus Flaechen): je Tor ein Actor `BFArenaGoalNetMeshP` (+X) / `BFArenaGoalNetMeshM` (−X, 180° gedreht), Ursprung Torlinienmitte am Boden; NoCollision, CastShadow aus; wird nach dem Rampen-Aufraeumen erzeugt (kein Namenskonflikt bei mehrfachem `Build()`). Log `G3: Tornetz BFArenaGoalNetMeshM/P geladen aus ...\bf_goal_net.obj: 3520 Dreiecke, 1940 Punkte`.
  - Die alten Balken-Netzlinien entfallen, bleiben nur als Fallback aktiv, wenn `M_BFNet` fehlt.
  - **Flutlicht-Baenke:** 4 sichtbare Lampenbaenke an den Arenaecken ueber den 4 Punktlichtern (`(±4700, ±3650, 2280)`): dunkles Metallgehaeuse (110×560×270), 6 leuchtende Lampenfelder (Glow, HDR 4,2/4,3/4,5), zur Feldmitte `(0,0,250)` geneigt; Engine-Boxen, NoCollision, CastShadow aus (reine Optik).
- **Tribuenen:** unveraendert aus G1b (4 Stufen je Seite, Sitzbloecke, Zuschauerpunkte hinter Glas).
- Keine Aenderung an Physik, Protokoll, Hitbox, Sicht-Skalen oder Kollisionsgeometrie.

## Messung vorher/nachher

| | Log | FPSAVG | Bilder |
|---|---|---|---|
| vorher | G2-Autoshot (28.12.2026) | 135,17 | `.ai\grafik\G3_before_kickoff.png`, `G3_before_drive.png` (Kopien von `G2_after_*`) |
| nachher | `.ai\grafik\G3_autoshot.log` | 142,66 | `.ai\grafik\G3_after_kickoff.png`, `G3_after_drive.png`, `G3_goal_crop.png` |

Autoshot Exit 0. Erster Lauf noch mit „Preparing Shaders (1)" (neues Material `M_BFNet`, Himmel/Kickoff-Bild unvollstaendig), zweiter Lauf sauber (142,66 FPS, +7,5 gegenueber G2-Messung – im Rauschen/Systemlast). Sicht: Flutlicht-Baenke an den Dachecken mit weissen Lampenfeldern im dunklen Gehaeuse; im Tor feines helles Netz vor der teamfarbenen Torraum-Wand (`G3_goal_crop.png`).

## Pruefungen

- `tools\art\verify_goal_net.py`: alle Checks OK (bbox, Dreiecke 3520, vt je v, Woelbung bis Torraum-Grenze)
- `tools\art\assetgate.ps1`: ASSETGATE OK (Exit 0)
- `tools\physiktest.ps1`: Build Succeeded, **78/78 Tests**, 31 Messwerte unveraendert, PHYSIKTEST PASS
- `tools\nettest.ps1 -Port 7778`: NETTEST PASS (inkl. 3D-Nachweis, Ablehnungsgrund)
- Headless-Smoke `-game -autotrain -nullrhi -nosound`: Exit 0, Log `G3: Tornetz BFArenaGoalNetMeshM/P geladen ... 3520 Dreiecke, 1940 Punkte`, keine Fatal/Assert
- **Nachtrag (Torrahmen, ohne Netz) erneut geprueft:** `assetgate.ps1` ASSETGATE OK; `physiktest.ps1` **78/78**, 31 Messwerte unveraendert; `nettest.ps1 -Port 7778` NETTEST PASS; Headless-Smoke Exit 0, keine Fatal/Assert
- **Nachtrag 2 (Tribuenen-Korridor, runder Torraum) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78**, 31 Messwerte unveraendert; `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 3 (Glas-Torraum, Rueckwand unten gerundet, Torlinie, Z-Fight-Fix) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78**, 31 Messwerte unveraendert; `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 4 (Kollisions-Tunnel, getoente Glasrueckwand, Team-Markierungen) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Legacy-Messwerte unveraendert, RocketSim-Messwerte siehe Nachtrag 4), `Arena.Dimensions/Normals/Seams/Determinism` gruen; `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 5 (Team-Rahmen, blauer Torraum sichtbar, LED-Pads) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 6 (Pads ueber Feldlagen, Gluehsaeulen) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 7 (kurze/glasige Strahlen, Einsammeln = Leuchten aus) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 8 (P12l Pad-Pickup bei 100 Boost) erneut geprueft:** `physiktest.ps1` **78/78** (PadPickup-Wache: 100 Boost -> 0 Ereignisse, Pad aktiv; 33 Boost -> Pickup); `assetgate.ps1` OK; `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 9 (Linien-Flackern behoben, LED-Band im Torrahmen) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 10 (Mittelkreis-Flackern behoben) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 11 (einheitliche Linienhoehe 8,0, Pads darueber 9,7/12,2) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0
- **Nachtrag 12 (Feldtextur M_BFField, eine Ebene, Pads flach darueber) erneut geprueft:** `assetgate.ps1` OK; `physiktest.ps1` **78/78** (31 Messwerte unveraendert); `nettest.ps1` NETTEST PASS; Headless-Smoke Exit 0 (Log `G3: Feldtextur-Material auf Bodenplatte gesetzt (M_BFField)`)

## Offen

- Sichtabnahme des Nutzers (Netz-Optik, Flutlicht-Baenke, Groesse/Position); moegliche Feinjustierung: Fadendicke (`Thread`), `Tiles`, Bankgroesse/-position.
