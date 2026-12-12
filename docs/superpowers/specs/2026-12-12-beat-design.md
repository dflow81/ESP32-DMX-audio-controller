# Beat- und Drop-Erkennung verbessern

Stand: 12.12.2026 · im Gespräch mit David festgelegt

## Wozu

Das Licht soll **jeden Beat** treffen – bei allem von Schlager bis EDM – und **Drops nur bei EDM**
auslösen. Heute ist jeder erkannte Kick direkt ein Beat: fehlt ein Kick (Schlager/Pop ohne Kick auf
jedem Schlag, durchgehender Sub‑Bass, Breakdown), passiert auf diesem Schlag nichts, und das Tempo
wackelt. Der Energiesprung‑Weg der Drop‑Erkennung kann bei lauter einsetzenden Schlager‑Refrains
auslösen.

Gelungen ist es, wenn auf erzeugten Testsignalen (unten) praktisch alle Beats im richtigen Abstand
kommen, Tempo stabil bleibt, Drops in EDM‑Mustern erkannt und in Nicht‑EDM‑Mustern nie ausgelöst
werden. Tests mit echten Musikstücken holen wir später nach (David liefert Titel).

## Ist‑Zustand (src/audio.cpp)

- 1024 Samples @ 44,1 kHz, nicht überlappend (alle 23 ms), FFT mit arduinoFFT: im Mittel 9,7 ms,
  max. 16,5 ms Rechenzeit pro Fenster (41 % von Core 0).
- Kick/Snare/Hi‑Hat = Bandenergie über gleitendem Mittel × Faktor; Kick → `beatCount++`.
- BPM aus Kick‑Abständen (80/20‑Glättung), 4 s ohne Kick → BPM 0.
- Drop: Breakdown (≥ 1,5 s ohne Kick nach Groove) + starker Kick, oder Energiesprung.
- Verbraucher: `beatCount`/`lastBeatMs`/`state.beat` (Effekt‑Schritte, Farbwechsel, Moving Heads,
  Cue‑Liste/Auto‑Show in Beats), `audioKickCount`/`lastAudioKickMs` (Standby, Display‑Ruhe,
  Energie‑Einstufung der Smart‑Auto‑Show), `kickEnergy`/`snareCount`/… (Lichtorgel, Snare‑Blitz),
  `bpm`, `drop*`. Tap‑Tempo (`bpmLocked`) und Sync‑Slave (`syncReceiving`) haben Vorrang.

## Ziele

- **esp-dsp statt arduinoFFT** (im Arduino‑Paket enthalten). Fenster 1024, **Schrittweite 512**
  (Auswertung alle 11,6 ms) – die Rechenzeit muss das tragen.
- **Onset‑Stärke** pro Schritt: positiver Anstieg der log‑komprimierten Spektren (spectral flux),
  mehrere Bänder, Bass stark gewichtet. Robust gegen durchgehenden Bass.
- **Tempo** aus der Autokorrelation der Onset‑Kurve der letzten ~6 s, Bereich ~70–180 BPM, mit
  Vorliebe für 90–150 BPM gegen Halb/Doppel‑Fehler; Tempo ändert sich nur, wenn das neue Tempo
  über mehrere Sekunden klar besser passt.
- **Taktuhr (Variante B, entschieden):** läuft mit dem geschätzten Tempo, wird von starken Onsets
  nahe dem erwarteten Schlag sanft in der Phase nachgezogen, setzt `beatCount`/`lastBeatMs`. Beats
  kommen also auch auf Schlägen ohne Kick. **Latenzausgleich:** Beat wird um eine einstellbare
  feste Zeit (Startwert ≈ 40 ms, Konstante) vorgezogen.
- **Breakdown (David: Variante b):** Takt läuft weiter, aber „gedämpft“: neue Größe
  `beatStrength` (0…1) = wie stark der Schlag tatsächlich in der Musik war; Pump‑Effekt (und was
  sonst „Puls auf den Schlag“ ist) skaliert damit. Farbwechsel/Schritte laufen weiter.
  Wann der Takt anhält: siehe „Nach der Prüfung festgelegt“.
- **Kicks bleiben eigene Ereignisse:** `audioKickCount`/`lastAudioKickMs` zählen weiter nur echte
  Kicks aus der Musik (Standby, Display, Energie‑Einstufung). Uhr‑Beats zählen dort nicht.
- **Drops nur bei EDM:** Breakdown‑Logik bleibt; zusätzlich EDM‑Prüfung vor dem Breakdown:
  gleichmäßiger Kick auf (fast) jedem Schlag („four on the floor“) bei ~115–150 BPM über mehrere
  Takte. **Energiesprung‑Weg entfällt.**
- Lichtorgel‑Energien (`kickEnergy`, `snareEnergy`, `hihatEnergy`, `level`, Spektrum, Einmessen)
  verhalten sich wie bisher (gleiche Bänder/Größenordnung), damit Einmessen und Effekte passen.
- **Tests auf dem PC:** Auswertung als eigenes Modul ohne Arduino (wie `pins`), Host‑Test speist
  erzeugte Testsignale ein und misst Treffer / fehlend / zu viel (Toleranz ±50 ms), Tempo‑Fehler
  und Drops.

## Nach der Prüfung festgelegt

- **Takt hält erst bei Stille an (David, Variante a):** Solange Musik zu hören ist (Pegel über der
  Rauschschwelle), läuft die Taktuhr mit gemerktem Tempo und gemerkter Phase gedämpft weiter – bis zu
  30 s ohne Schläge (lange Breakdowns mit Flächen/Gesang). Anhalten (BPM 0) erst nach ~4 s Stille
  (nichts über der Rauschschwelle) oder nach 30 s ohne Schläge. Beim Drop sitzt der Takt sofort.
- **Vor dem ersten sicheren Tempo (Builder‑Call):** Starke Kicks zählen direkt als Beat, wie heute, damit
  beim Musikstart kein Licht später kommt. Sobald die Taktuhr sicher ist, übernimmt sie (ohne doppelte
  Beats an der Übergabe). Gleiches nach einem Anhalten.
- **Dämpfung (Builder‑Call):** Nur die Helligkeit des Pump‑Effekts skaliert mit `beatStrength`
  (Farbe schaltet weiter). Moving Heads, Snare‑Blitz, Disco‑Farbwechsel, Anzeigen unverändert.
- **Sync/Tap (Builder‑Call):** Sync‑Protokoll bleibt unverändert; auf Slaves und bei Tap‑Tempo ist
  `beatStrength` = 1.

## Testsignale (erzeugt, Wahrheit bekannt)

- EDM 4/4 128 BPM mit Sub‑Bass‑Linie, Hi‑Hats; Breakdown 8 Takte ohne Kick (Flächen + Hi‑Hats leise) → Takt läuft durch, Drop. Langer Breakdown 30 s nur Fläche → Takt läuft durch. Varianten 124/140.
- Breakdown mit einem Takt Kick dazwischen (Techno‑Muster) → genau ein Drop.
- Schlager/Discofox ~120–135 BPM: Kick auf 1+3 oder unregelmäßig, Off‑Beat‑Bass, Snare 2+4;
  lauter einsetzender Refrain → **kein Drop**, Beats auf jedem Schlag.
- Pop/Hip‑Hop ~90 BPM mit Kick‑Lücken; Rock mit wechselnder Kick‑Figur.
- Tempowechsel (120 → 128), Stille → Musik, Rauschen allein (keine Beats), Musik aus → BPM 0 nach ~8 s.

## Nicht‑Ziele

- Takt‑/Taktanfang‑Erkennung („die 1“), Tonart, Genre‑Erkennung über das Nötige für Drops hinaus.
- Änderungen an Effekten außer der Dämpfung über `beatStrength`.
- Neue Bedienelemente (Latenz, Empfindlichkeit) – nur Konstanten.

## Anti‑Ziele

- Weniger erkannte Beats als heute bei klarem 4/4‑Kick, oder spürbar späteres Licht.
- Drops bei Schlager/Pop.
- Audio‑Task überlastet Core 0 (WLAN/Display leiden) – Rechenzeit muss deutlich unter der
  Schrittweite bleiben.
- Tap‑Tempo, Sync‑Slave, Einmessen, Standby verhalten sich anders als heute.

## Ansätze

- A: Kick‑basiert verbessern (Flux + Uhr, Tempo aus Kick‑Abständen) – wenig Umbau, aber bei Musik
  ohne Kick auf jedem Schlag wackelig.
- **B (gewählt):** Onset‑Kurve + Autokorrelation + Taktuhr mit Phasennachführung – robust, fängt
  Halb/Doppel‑Tempo ab, braucht esp-dsp und überlappende Fenster.
- C: BTrack/aubio – GPL, für PC gebaut – verworfen.

## Dem Builder überlassen

- Genaue Bänder/Gewichte der Onset‑Kurve, Kompression, Schwellen, Autokorrelations‑Fenster und
  Glättung, Phasen‑Nachführungsstärke, Wert von `beatStrength` auf Uhr‑Beats ohne Onset.
- Wie die erzeugten Testsignale klingen (einfache Synthese reicht: Sinus‑Kick mit Tonhöhen‑Abfall,
  Rauschen für Snare/Hi‑Hat, Sägezahn‑Bass).
- Modulschnitt (z. B. `beat.h/.cpp` für Onset/Tempo/Uhr/Drop, `audio.cpp` behält I2S/FFT/Energien).
