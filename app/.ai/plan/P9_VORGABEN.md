# P9 – Vorgaben aus den Gegenprüfungen (Stand 25.12.2026)

Vor dem Umschalten auf `rocketsim` als Standard:

- Fahrtest ausdrücklich auch in der **Auto-Kamera** (Taste C): Flip vorwärts, Flip rückwärts, Wandfahrt, Deckenfahrt. (Grund: P7b-Review Fund 1/7 – Kamera-Schwenk bei Flip, Kamerahöhe an der Decke.)
- **Netztest um 3D-Nachweis erweitern:** Client protokolliert aus `SimRot` zusätzlich `|Fwd.Z| > 0,2` (nicht nur `SimRotChanged`), und im Ablehnungsfall prüft das Skript die Client-Meldung auf „Protokollversion“. (P7b-Review Fund 6.)
- **Shipping-Build** einmal bauen und Ergebnis notieren (offen seit P5a).
- Nach ausdrücklicher Freigabe des Nutzers `rocketsim` Standard setzen; Legacy-Code bleibt bis zu einem eigenen Auftrag liegen.
