# Blechfussball – Projektüberblick

## Ziel
Eigenständiges 3D-Blechfußball-Spiel (Standard-Soccar) mit 1v1–4v4, Online ausschließlich über einen Host (Listen-Server), Zielplattformen Windows und Linux.

## Technik
- Godot 4.8 Standard, reines GDScript, ENet-Mehrspieler (in Godot enthalten).
- Keine Plugins, keine externen Dienste, keine Original-Assets.

## Aufbau
- `src/config.gd` – zentrale Werte (Arena 100×76×18 m, Tor 18×6 m, Ball r=1,1 m, Auto 2,2×1,5×0,8 m, Boost 33/100, Pads 6 groß/28 klein, Match 300 s, Countdown 3 s, Torpause 2,5 s, Respawn 3 s, Netz 60 Hz/30 Hz).
- `src/sim/` – reine Logik: `car_sim.gd`, `ball_sim.gd`, `boost_pads.gd`, `game_sim.gd` (Host-autoritativ), `bot_ai.gd` (Offline-Bots), `training_sim.gd` (Training: frei/Schuss/Flanke).
- `src/net/` – `lobby.gd` (Regeln), `net.gd` (ENet-Listen-Server, RPCs, Snapshots, Reconnect 30 s, Ping).
- `src/game/world.gd` – 3D-Arena, Fahrzeuge, Ball, Pads, Kamera, prozedurale Sounds.
- `src/ui/` – `ui_theme.gd` (Design), `menu_ui.gd`, `lobby_ui.gd`, `hud.gd` (HUD, Pause, Ergebnis, Trainingsanzeige).
- `src/main.gd` – Ablaufsteuerung, Host-Tick, Client-Vorhersage/Abgleich, Offline-Sitzungen (Bots/Training), Gamepad-Fallback.
- `tests/` – Logik-Tests, Smoke-Test, Netzwerk-Harness, End-to-End-Main-Flow.
- `docs/research.md` – Recherche zur lokalen Rocket-League-Installation.

## Entscheidungen
- Host simuliert mit 60 Hz, sendet 30 Snapshots/s (`unreliable_ordered`); Clients senden Eingaben (`unreliable_ordered`); Lobby/Matchsteuerung `reliable`.
- Client-Vorhersage mit demselben `CarSim`, weiche Korrektur (20–30 %) bzw. harte Korrektur bei > 3 m oder > 30 Boost Abweichung.
- Slots 0..n−1 = Blau, n..2n−1 = Orange; Snapshots sind slot-indiziert (unabhängig von Peer-IDs).
- Kein Wände-/Deckenfahren für Fahrzeuge; Air Roll nur visuell.
- Werte sind eigene Designwerte; Originalwerte waren in der lokalen Installation nicht im Klartext auffindbar.
