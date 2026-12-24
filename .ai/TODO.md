# TODO

## Offen (Unreal-Port)
- [x] Passwort-Ablehnung beim Beitreten testen (falsches Passwort → Client wird abgewiesen) — bestanden 2026-12-23 (`app/tools/pwdtest.ps1`).
- [ ] Echte LAN-Runde mit mehreren Rechnern, inkl. 2v2/3v3/4v4, Reconnect und Host-Ausfall.
- [ ] Audioausgabe (prozedurale Töne, Motor) hörbar prüfen.
- [x] Windows-Packaging (Shipping-Build) erstellt und getestet — `dist\Win64`, RunUAT ExitCode 0; `-autotrain`-Smoke-Test der Shipping-EXE gruen (Probe in `%LOCALAPPDATA%\Blechfussball\Saved\bf_client_probe.txt`). Neu gebaut 2026-12-24 nach Audio-/Controller-Änderungen.
- [ ] Linux-Build/Test auf einem Linux-Rechner (hier kein Cross-Compile-SDK verfügbar).

## Erledigt (Unreal-Port)
- [x] Graphics-Pass (2026-12-24): Arena (Streifen/Linien/Paneele/Tribünen), Beleuchtung mit Bloom, pulsende Boost-Pads, Auto/Ball-Optik, HUD/Menü-Redesign; schwarzes 3D-Bild durch Himmels-Schatten + SpringArm-Rotation behoben; Editor- und Shipping-Screenshots hell, `-autotrain`-Smoke-Tests grün.
- [x] Bot-/Training-Optik, Kamera und HUD sichtgeprüft: Arena-Geometrie-Fix (`AStaticMeshActor`-Spawn statt nacktem `AActor`, damit Spawn-Transform nicht verloren geht), Beleuchtung und Material-Faerbung korrigiert; Screenshot 2026-12-23 bestätigt Innenraum/Boden/Tore/Pads/HUD; Debug-Logging entfernt, Smoke-Test `-autotrain` erneut grün.
- [x] C++-Projekt mit Arena/Physik/Werten gemäß dokumentierter RL-Vorgaben (Godot-Referenz read-only).
- [x] Online-Lobby: Listen-Server, Join über IP/UDP + Port + optionales Passwort, Lobby mit Ready-Zähler.
- [x] NetTest bestanden (2026-12-23): Host + Client getrennte Prozesse über 127.0.0.1, Lobby=2 auf beiden Seiten. Erneut bestanden 2026-12-24 nach Host-Port-Fix (`UWorld::Listen` mit explizitem Port).
- [x] Prozedurales Audio integriert und verdrahtet (2026-12-24): `USoundWaveProcedural`-One-Shots + `Client_PlayFX`-Routing; hörbare Prüfung noch offen.
- [x] `BFPlayerController` von Stub auf vollständige Implementierung umgeschrieben (RPCs, Auto-Tests, Eingaben) (2026-12-24).

## Godot-Referenzphase (abgeschlossen, read-only)
- Alle 6 Testgruppen grün (Logik 174, Smoke, Netzwerk-Harness, End-to-End, Lokalmodi, Physik-Labor).
- Export-Templates nie installiert — durch Unreal-Port abgelöst.

## Mögliche Erweiterungen (nicht beauftragt)
- [ ] Client-Vorhersage für das Physikmodell (lokal simuliertes Auto mit Abgleich).
- [ ] Wände-/Deckenfahren für Fahrzeuge.
- [ ] Paraden-Statistik, Chat und Matchhistorie.