# P9 – Fahrtest-Katalog (Abnahmeliste für den Nutzer)

Entwurf von Arbeitstier (25.12.2026), gekürzt und gegen `REFERENZWERTE.md` korrigiert. Einheit: 1 uu = 1 cm.
Erwartungen sind Sollwerte, keine Physikkonstanten. In P9 werden Ist-Werte notiert und mit der Spalte „Erwartung“ verglichen.

| Nr | Manöver | Aufbau | Eingabe | Erwartung | So prüfen |
|---|---|---|---|---|---|
| 1 | Stand | Auto leer auf ebenem Boden | keine | v = 0, Ursprung ~17 uu über Boden | Position, Bodenkontakt |
| 2 | Höchsttempo ohne Boost | gerade Bahn ≥ 60 m | Gas 4,1 s halten | erreicht ~1410 uu/s nach ~3–4 s | max. Längstempo |
| 3 | Höchsttempo mit Boost | gerade Bahn, voller Boost | Gas + Boost | Kappe ~2300 uu/s | max. Tempo ≈ 2300 |
| 4 | Supersonic-Schwelle | lange Bahn mit Boost | bis Plateau beschleunigen | ab 2200 supersonic, bleibt bis 2100 für 1 s | Flag-Verlauf |
| 5 | Bremsen | Tempo ~2000 uu/s | Bremse halten | −3500 uu/s² bis Stillstand, kein Rückwärts über 0 | dv/dt im Bremsfenster |
| 6 | Ausrollen | Tempo ~1400 uu/s | alles loslassen | −525 uu/s² bis 0 | dv/dt im Rollfenster |
| 7 | Gas in der Luft | Sprung, dann loslassen | Gas in der Luft | leichter Vorwärtsschub ~66,7 uu/s² | Längsbeschleunigung in der Luft |
| 8 | Boost-Verbrauch | Start 33,3 Boost | Boost geradeaus halten | 33,3/s, leer nach ~1 s | Boost über Zeit |
| 9 | Boost am Boden | mäßiges Tempo | Gas + Boost am Boden | ~991,7 uu/s² | Längsbeschleunigung |
| 10 | Boost in der Luft | in der Luft, Boost vorhanden | Boost | ~1058,3 uu/s² | Betrag der Beschleunigung |
| 11 | Kurzer Sprung | fahren, Sprung antippen | kurzer Tastendruck | senkrecht ~292 uu/s beim Abheben | v_z im ersten Luftframe |
| 12 | Gehaltener Sprung | wie 11 | Sprung bis 0,2 s halten | deutlich höher, Apex etwa 2,5× Kurzsprung | Apex-Vergleich 11/12 |
| 13 | Doppelsprung | nach dem ersten Sprung | zweiter Sprung innerhalb 1,25 s | angenommen; später abgelehnt | Zeitdifferenz der Sprünge |
| 14 | Flip vorwärts | aus geradem Sprung | Sprung + kurzer Vorwärtsschub | Drehung um die Querachse, Nase nach unten, Drehimpuls 0,65 s | Drehrichtung, Drehwinkel |
| 15 | Flip seitwärts | in der Luft | Sprung + kurzer Seitenschub | Rolle um die Längsachse in Schubrichtung | Rollwinkel-Richtung |
| 16 | 180°-Wende | lange Bahn, volles Gas | Vollgas + voller Lenkeinschlag | 180° in ~1,55 s, 90° in ~0,78 s | Yaw über Zeit |
| 17 | Powerslide | Tempo ~2000 | Handbremse/Drift halten | Heck bricht aus, Tempo bleibt > 1400 möglich | Schräglaufwinkel, Tempo |
| 18 | Luft-Nicken | hoher Sprung | in der Luft Gas bzw. Rückwärts halten | Nase runter mit Gas, Nase hoch mit Rückwärts | Nickrichtung |
| 19 | Luft-Drehrate | in der Luft | dauerhaft Steuern/Rollen | höchstens 5,5 rad/s je Achse | max. Drehrate |
| 20 | Ball-Freifall | Ball aus ~10 m | kein Kontakt | 650 uu/s² | dv_z im freien Fall |
| 21 | Ball-Rückprall | Ball aus 10 m fallen lassen | senkrecht | Rückprallhöhe ≈ 3,6 m (Faktor 0,6) | Apex nach erstem Aufprall |
| 22 | Ball-Rollen | Ball am Boden, Schub | kein weiterer Kontakt | wird stetig langsamer | Tempo über Zeit |
| 23 | Ball-Höchsttempo | harter Schuss | messen | nie über 6000 uu/s | max. Balltempo |
| 24 | Ball auf dem Dach | langsam unter den Ball fahren | Gas, freie Fläche | Ball bleibt auf dem Dach liegen und wird getragen | Ballhöhe, Kontakt |
| 25 | Kein Kleben | Ball langsam seitlich berühren | langsames Streifen | kein Haften, Abstoß nur aus Relativtempo | Ausgangs- gegen Eintrittstempo |
| 26 | Harter Schuss | Boost-Anlauf ≥ 2200 uu/s | Gas + Boost durch den Ball | deutlich härterer Abflug als bei 27 | Abflugtempo |
| 27 | Sanfte Berührung | gleicher Aufbau, ~800 uu/s | langsamer Kontakt | nur mäßige Ablenkung | Vergleichswert zu 26 |
| 28 | Wandfahrt | Wand am ebenen Boden | Gas zur Wand | klettert bis fast senkrecht, kein frühes Abfallen; Sprung von der Wand möglich | Winkel über Höhe, Wand-Sprung |
| 29 | Deckenfahrt | erreichbare Decke | auffahren, Gas halten | fährt an der Decke, löst sich und fliegt weiter, fällt dann | Ablauf Boden → Decke → Luft |
| 30 | Ruhehöhen/Hitbox | leere Arena | messen | Auto-Ursprung ~17 uu über Boden (Hitbox 120,5 × 86,7 × 38,7, +13,9 vorn, +20,8 hoch); Ball-Ruhehöhe 93,15 uu | statische Maße |

Nur zu nennen (Regeln, keine Physik): Anstoß in allen 5 Aufstellungen, Tore, Pads (klein 12 / groß 100, Wiederkehr 4 / 10 s), Boost-Regeneration über 100, Demolition nur bei Supersonic, Respawn nach 3 s, Training (frei, Schuss, Flanke), Bots.
