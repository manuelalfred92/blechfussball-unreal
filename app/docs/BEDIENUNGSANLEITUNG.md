# Blechfussball – Bedienungsanleitung (Entwurf)

Stand 25.12.2026. Grundlage: Entwurf von Arbeitstier; Angaben zu Steuerung und Modi aus dem aktuellen Projektstand.
Mit „(noch offen)“ markierte Stellen sind vor einer Veröffentlichung zu ergänzen.

## 1. Was ist Blechfussball?

Blechfussball ist unser eigenes 3D-Blechfußball-Spiel auf Unreal Engine 5.9 mit eigenem Namen und eigener Optik: Autos spielen mit einem Ball Fußball. Es ist nicht Rocket League – es werden keine Assets, Modelle oder Marken von Rocket League verwendet (siehe Abschnitt 7). Boost, Pads und Demolition folgen den Regeln in Abschnitt 4.

## 2. Start und Menüs

- **Hauptmenü:** Auswahl zwischen lokalem Match, Online, Training und Einstellungen.
- **Lokales Match:** gegen Bots, 1v1 bis 4v4. Ein Match startet nur mit vollem Raster.
- **Online:** Der Host startet einen Listen-Server; Mitspieler treten per IP und Port bei. Kein Matchmaking, kein dedizierter Server.
- **Training:** drei Modi (siehe Abschnitt 5).
- **Einstellungen:** (noch offen)

## 3. Steuerung

### Tastatur

Standardbelegung (jede Aktion hat eine Taste; im Spiel änderbar, siehe unten):

| Taste (Standard) | Wirkung | In der Luft |
|---|---|---|
| W | Gas | Nase nach unten |
| S | Bremse / Rückwärts | Nase nach oben |
| A / D | Lenken | Gieren links / rechts |
| Q / E | (am Boden ohne Funktion) | Rollen links / rechts |
| Leertaste | Springen (tippen = kurz, halten = höher) | mit Richtungstaste Doppelsprung / Flip |
| Shift links | Boost | – |
| Strg links | Drift / Handbremse (Powerslide) | – |
| C | Ball-Kamera umschalten | – |
| Tab | Spielerliste | – |
| R | Ball zurücksetzen (Training) | – |
| T | Auto zurücksetzen (Training) | – |
| Esc | Pause (fest, nicht änderbar) | – |
| Alt+Enter oder F11 | Vollbild | – |

**Tastenbelegung ändern (Tastatur):** Im Hauptmenü unter **Einstellungen → „Tastenbelegung ändern (Tastatur)“** (auch über **Steuerung**) und im Pausenmenü unter **„Tastenbelegung ändern (Tastatur)“**. Aktion anklicken, dann die neue Taste drücken; **Esc** bricht die Aufnahme ab. Eine bereits belegte Taste wird mit der anderen Aktion getauscht (alle Tasten bleiben eindeutig). „Standard wiederherstellen“ setzt die Belegung zurück. Die Belegung wird in `blechfussball_settings.txt` gespeichert; die Gamepad-Belegung bleibt fest.

### Gamepad

| Eingabe | Wirkung | In der Luft |
|---|---|---|
| Rechter Trigger | Gas | – |
| Linker Trigger | Bremse / Rückwärts | – |
| Linker Stick (X) | Lenken / Gieren | Gieren links / rechts |
| Linker Stick (Y) | Nase nach unten / oben (Gas / Rückwärts) | Nicken |
| Rechter Stick (X) | Rollen | Rollen links / rechts |
| A | Springen | – |
| B | Boost | – |
| X | Drift / Handbremse | – |
| Y | Ball-Kamera | – |
| Start / Menu | Pause | – |

## 4. Spielablauf

- **Anstoß:** Ball in der Mitte, Autos in ihren Halbpositionen.
- **Tor:** zählt pro Team; nach Spielende wird eine Ergebnisanzeige gezeigt.
- **Gleichstand bei Ablauf der Zeit:** Verlängerung.
- **Boost-Start:** jedes Auto beginnt mit 33 Boost.
- **Boost-Pads:** 6 große Pads geben 100 Boost (Wiederkehr nach 10 s), 28 kleine Pads geben 12 Boost (Wiederkehr nach 4 s).
- **Demolition:** nur bei Supersonic möglich.
- **Respawn nach Demolition:** 3 s.
- Pause-Menü (Esc), Spielerliste (Tab), Ball-Kamera und Ergebnisanzeige stehen während und nach dem Match bereit.

## 5. Trainingsmodi

- **Freies Training:** nach einem Tor kehrt der Ball in die Mitte zurück.
- **Schusstraining:** der Ball erscheint an wechselnden Positionen vor dem Tor.
- **Flankentraining:** hohe Bälle in Tornähe.
- Der Trainingszähler zeigt Tore, Versuche und die aktuelle Serie.

## 6. Online

- Der Host betreibt einen autoritativen Listen-Server; Clients senden nur Eingaben.
- Beitritt über die IP-Adresse und den Port des Hosts; kein Matchmaking, kein dedizierter Server.
- Lobby: Team wechseln, Spieler entfernen (Kick), Format wechseln, Passwort für geschützte Sitzungen.
- Weitere Host-/Client-Details: (noch offen)

## 7. Rechtliches / Verhältnis zu Rocket League

Blechfussball verwendet einen eigenen Namen, eigene Optik und nur selbst erstellte Assets. Es werden keine Assets, Modelle oder Marken von Rocket League genutzt oder benötigt. Das Spiel ist vom Genre inspiriert, nicht von kopierten Inhalten. Weitere rechtliche Formulierungen: (noch offen); siehe `CREDITS.md`.
