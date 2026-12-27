# Blechfussball – Unsloth-Seedset (Workflow-/Regelverhalten)

Kleines, bewusst begrenztes Seed-Paket für einen lokalen, sichtbaren
Unsloth-Workflow. Es ist **kein fertiges Fine-Tuning-Dataset**: Es liegen
keine geprüften Aufgaben-Patch-Paare vor. Die Beispiele trainieren nur
Arbeits- und Regelverhalten, keine Physik, keinen Code und keine
Projektstände.

## Dateien

| Datei | Inhalt |
|---|---|
| `train.jsonl` | 8 Chatbeispiele (`system` / `user` / `assistant`) |
| `eval.jsonl` | 3 zurückgehaltene Prüfbeispiele, nicht in `train.jsonl` enthalten |

Format: Je Zeile ein JSON-Objekt mit `messages`. Die Antworten sind kurz
und lehnen Erfindungen, Umgehungen und fremde Inhalte ab.

## Datenquelle und Grenzen

- Grundlage sind nur `AGENTS.md`, `.ai/PLAN.md` und ein mit Quelle
  zitierter Wert aus `.ai/plan/REFERENZWERTE.md` (Ballradius und
  Ballmasse, Quellen W und S).
- Es wurden keine Unreal-Quellen geändert und keine Modelle geladen,
  heruntergeladen oder gewechselt.
- Behandelt werden unter anderem: verbindliche Paketreihenfolge und
  Statusführung, ein Paket pro Sitzung, keine späteren Pakete vorziehen,
  nur ausgeführte Prüfungen melden, Host autoritativ mit Eingaben von
  Clients, nach Netzwerkänderung `tools\nettest.ps1`, keine Inhalte aus
  Rocket League, unbelegte Werte als Parameter und ungeprüft.
- Keine erfundenen Physikzahlen, Code-Fixes, Testergebnisse oder
  Projektstände. Ein Beispiel nennt die Wand-Decke-Rampe ausdrücklich
  als ungeprüft, statt einen Radius zu behaupten.
- Enthalten sind keine Zugangsdaten, privaten absoluten Pfade oder Roh-Logs.

## Lokale Nutzung in Unsloth Desktop (nur sichtbar)

1. Unsloth Desktop sichtbar öffnen und das Modell dort selbst laden bzw.
   auswählen. Kein Hintergrundladen, Download oder Modellwechsel durch
   einen Assistenten – nur auf ausdrücklichen Wunsch des Nutzers.
2. `train.jsonl` nur als Startpunkt prüfen und, falls das gewählte
   Desktop-Format abweicht, die Chat-Vorlage dort sichtbar anpassen.
   `eval.jsonl` beim Training nicht mischen; sie bleibt eine
   zurückgehaltene Prüfung.
3. **Format beachten:** GGUF-Dateien sind typischerweise Inferenzformate.
   Für Supervised Fine-Tuning (SFT) ist häufig ein trainierbarer
   Checkpoint (zum Beispiel safetensors / Basis-Modell aus dem
   Hugging Face-Format) und ein LoRA-Workflow nötig. Zuerst prüfen,
   welches Format Unsloth Desktop für das gewählte Modell tatsächlich
   anbietet, statt ein GGUF blind zum Training zu geben.
4. **Kleines VRAM-Budget realistisch sehen:** LoRA reduziert nur die
   trainierbaren Parameter. Basismodell, Aktivierungen und Optimizer
   brauchen weiterhin Speicher. Mit kleinem Rang, Batchgröße 1 und
   Gradientenakkumulation beginnen, die Schätzung im Desktop vertrauen
   und bei Speicherproblemen stoppen statt Einstellungen zu raten.
   Acht Beispiele verändern allenfalls Verhaltensneigung; sie lehren
   keine verlässliche Physik oder Codequalität.

## Sinnvolle nächste Datensammlung

Erst später, und nur aus nachweisbaren Fällen:

- menschlich akzeptierte Patches mit zugehöriger Aufgabe und
  Plan-Abschnitt,
- dazu die tatsächlich ausgeführten Befehle und deren echte Ergebnisse,
- Status vor und nach der Änderung sowie Quellen für genannte Werte,
- danach manuelle Sichtprüfung: keine Rocket-League-Inhalte, keine
  Zugangsdaten/Pfade/Logs, keine erfundenen Ergebnisse, keine Duplikate
  gegenüber `eval.jsonl`.

Erst wenn daraus eine deutlich größere, geprüfte Sammlung entsteht, ist
eine Aussage über einen sinnvollen SFT-Lauf belastbar.

## Prüfung ohne Modell

Jede Zeile einzeln mit einem JSON-Parser prüfen, auf `messages` mit den
Rollen `system`, `user`, `assistant` in dieser Reihenfolge, auf
nicht-leere Inhalte und darauf, dass `eval.jsonl` keine Zeile aus
`train.jsonl` wiederholt. Zusätzlich textuell nach absoluten Pfaden und
Zugangsdaten-Mustern suchen.
