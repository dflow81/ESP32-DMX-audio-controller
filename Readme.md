![ESP32 DMX Logo](doc/Logo.png)

**Deutsch** | [English](Readme.en.md)

[![ESP32 DMX Controller – Video](https://img.youtube.com/vi/crHU-leWDkY/maxresdefault.jpg)](https://youtu.be/crHU-leWDkY?si=FmBRcN0zoc1HT1VW)

# 🎛️ ESP32 DMX Audio‑Reactive Controller

Ein audio‑reaktiver DMX‑Controller auf Basis eines ESP32. Er hört über ein I2S‑Mikrofon mit,
erkennt Beats, Tempo und Drops und steuert damit RGB‑Lampen, PARs, Moving Heads und eine
Nebelmaschine. Bedient wird er komplett über eine Web‑Oberfläche im Browser – am Handy,
Tablet oder PC, auf Deutsch oder Englisch.

Ideal für Partys, Partyräume, kleine Bühnen und Installationen.

📘 **[Handbuch](docs/manual/Handbuch.md)** – die Bedienung Seite für Seite, mit Screenshots
([English manual](docs/manual/Manual.en.md)).

---

## 📸 Screenshots

| Live | Tasten (Handy) |
|---|---|
| ![Live](docs/manual/img/de/live.png) | ![Tasten](docs/manual/img/de/pads.png) |
| **Lampen & DMX** | **Live am Handy** |
| ![Lampen & DMX](docs/manual/img/de/lamps.png) | ![Live am Handy](docs/manual/img/de/live-phone.png) |
| **Lauflicht‑Editor** | **DMX‑Monitor** |
| ![Lauflicht-Editor](docs/manual/img/de/chase.png) | ![DMX-Monitor](docs/manual/img/de/monitor.png) |

Weitere Screenshots und Erklärungen im [Handbuch](docs/manual/Handbuch.md).

---

## 🚀 Funktionen

### 🎵 Audio
- I2S‑Mikrofon (z. B. INMP441), 1024‑Punkte‑FFT
- Erkennung von **Kick, Snare und Hi‑Hat**, BPM aus der Musik; ein **Takt** läuft auch durch
  Breakdowns weiter (gedämpft) – Schlager bis EDM, auch dichte Musik und synkopierte Kicks
  (Phase nach [BTrack](https://github.com/adamstark/BTrack)); folgt einem Liedwechsel in 2–3 s
- **Drop‑Erkennung**: Groove aus Kicks, Breakdown ohne Kick, kräftiger Kick; Build‑up mit
  ansteigenden Hi‑Hats; oder plötzlicher Energiesprung; abschaltbar, z. B. für Schlager
- **Tap‑Tempo** und „BPM fest“ – ein interner Takt ersetzt dann die Erkennung
- **Mikrofon einmessen** (Stille + Musik) für saubere Rauschschwellen in jedem Raum
- Live‑**Spektrum** (16 Bänder), Pegel und Beat‑Anzeige in der Web‑Oberfläche

### 💡 Effekte & Show
- **25 Effekte**, u. a. Fade, Rainbow, Chase, Bounce, Fire, Aurora, Strobe, Disco,
  Light Organ sowie die Audio‑Effekte **Pump**, **Snare Flash** und **Bass Wave**
- **Im Takt**: Effekte laufen auf ½, 1 oder 2 Beats pro Schritt
- **Weiche Übergänge** (einstellbar, auch pro Preset), **Breite** und **Intensität** pro Effekt
- **Farbpalette** mit 2–8 eigenen Farben für Chase, Disco, Fade & Co.
- **Gruppen** (bis zu 4) mit eigenem Effekt und eigener Farbe
- **Presets** (bis zu 16) mit Effekt, Farbe, Speed, Master, Gruppen und Palette
- **Auto‑Show**: Presets alle N Beats durchschalten – optional **passend zur Energie der Musik**
- **Cue‑Liste** (bis zu 32 Schritte) für feste Abläufe
- **Drop‑Reaktion**: Strobe, weißer Blitz, Farbexplosion oder Preset – optional mit Nebelstoß
- **Eigene Lauflichter** (4 Plätze, bis 8 Lampen × 16 Schritte) im grafischen Editor
- **Strobe**, **Blackout** und **Nebel** als Live‑Knöpfe (feste Leiste mit Master, auch am Handy)
- **Helligkeit folgt Lautstärke**, **Standby** ohne Musik, **Zeitplan** (Uhrzeit per Internet)

### 🎹 Tasten‑Seite
- **16 frei belegbare Tasten** (4 × 4) fürs Handy – Name, Farbe, Licht‑Aktion und Raumlicht‑Wert je Taste
- Aktionen: Preset, Effekt, Farbe, Strobe, Blackout, weißer Blitz, Cue‑Liste, Auto‑Show
- **Einrasten** oder **Halten** (Halte‑Tasten kehren beim Loslassen zum vorherigen Zustand zurück)
- **Raumlicht über Home Assistant** dimmen (MQTT), Tasten erscheinen auch als Knöpfe in Home Assistant
- Belegung im Controller gespeichert – alle Geräte sehen dieselben Tasten, die aktive leuchtet überall

### 🔦 Moving Heads
- Joystick‑Steuerung, Bewegungsbereich über Punkt A/B
- **BPM‑Automatik** mit Mustern: Kreis, Acht, Schwenk, Nicken, Zufall – versetzt (Welle) oder synchron
- **Positionen** speichern und anfahren (bis zu 8)
- Zusatzkanäle **Gobo, Farbrad, Prisma, Fokus**

### 🖥️ Bedienung & Einrichtung
- Web‑Oberfläche mit Live‑Bereich und einklappbaren Einstellungen, **Deutsch / Englisch**
- **DMX‑Monitor** mit **Kanaltest** und „Lampe finden“ (Lampe blinkt)
- **Vorlagen** für typische Fixture‑Belegungen (RGB, RGBW, PAR, Spot, Wash)
- Optionaler **Passwortschutz** für die gesamte Oberfläche
- **OLED‑Display** (IP, BPM, Effekt, Status) mit Einbrennschutz
- **Taster / Fußschalter** (bis zu 8): Strobe, Blackout, Nebel, Tap, Presets blättern, Blitz,
  Auto‑Show oder eine Taste der Tasten‑Seite
- **Pins in der Oberfläche einstellbar** (Mikrofon, DMX, Display, Taster) – auch für andere ESP32‑Boards

### 🌐 Netzwerk & Integration
- WLAN mit automatischem Hotspot und Wiederverbinden im Hintergrund
- **Updates direkt von GitHub** per Knopfdruck, außerdem per Datei‑Upload oder aus PlatformIO
- **Art‑Net / sACN (E1.31)**: Steuerung durch PC‑Lichtsoftware wie QLC+
- **MQTT / Home Assistant** mit automatischer Erkennung (Licht, Preset‑Auswahl, BPM‑Sensor,
  Knöpfe der Tasten‑Seite, Raumlicht‑Signal)
- **Mehrere Controller synchron** per ESP‑NOW (Master/Slave)
- **Backup & Wiederherstellung** aller Einstellungen als Datei

---

## 🔌 Hardware

### Komponenten
- ESP32 DevKit (ESP32‑WROOM)
- I2S‑Mikrofon INMP441 (oder ICS‑43434)
- RS485‑Transceiver MAX485 für den DMX‑Ausgang
- optional: 0,96" OLED 128×64 (SSD1306, I2C)
- optional: Taster / Fußschalter

Schaltplan, Platinenlayout und 3D‑Ansichten liegen im Ordner [`PCB/`](PCB/).

### Pinbelegung
Ab Werk gilt diese Belegung. Unter **System → Anschlüsse (Pins)** lässt sie sich ändern, ohne die
Firmware neu zu bauen (Display und Taster sind dort auch abschaltbar bzw. frei belegbar, siehe
[Handbuch 9.8](docs/manual/Handbuch.md#98-anschlüsse-pins)).

| Funktion | GPIO |
|---|---|
| I2S WS (LRCL) | 5 |
| I2S SCK (BCLK) | 18 |
| I2S SD (DOUT) | 19 |
| DMX TX → MAX485 DI | 32 |
| DMX Enable → MAX485 DE/RE | 33 |
| OLED SDA | 22 |
| OLED SCL | 21 |
| Taster Strobe (halten) | 25 |
| Taster Blackout (an/aus) | 26 |
| Taster Nebel (halten) | 27 |
| Taster Tap‑Tempo | 14 |
| Taster nächstes Preset | 13 |

Taster werden jeweils zwischen GPIO und GND angeschlossen (interne Pull‑ups, keine Widerstände nötig).
Das Display bekommt 3,3 V.

---

## 🛠️ Installation

1. Projekt in **VS Code mit PlatformIO** öffnen.
2. ESP32 per USB anschließen und **Upload** ausführen. Das Dateisystem (Web‑Oberfläche)
   wird danach automatisch mit hochgeladen.
3. Beim ersten Start öffnet der ESP32 den Hotspot **`DMX-Controller`** (Passwort `12345678`).
   Damit verbinden und `http://192.168.4.1` öffnen.
4. Auf der Seite **System** das eigene WLAN einrichten. Danach ist der Controller unter
   **`http://dmx-controller.local`** oder der IP erreichbar, die das Display anzeigt.
5. Unter **Lampen** die Lampen anlegen (Startadresse, Typ, optional Gruppe) und mit **Test** prüfen.
6. Auf der Seite **System** unter **Mikrofon & Standby** das **Mikrofon einmessen**.

Alles Weitere zur Bedienung steht im [Handbuch](docs/manual/Handbuch.md).

**Ohne PlatformIO:** Unter [Releases](../../releases) liegt `dmx-controller-<version>-komplett.bin`.
Mit dem [ESP Web Flasher](https://espressif.github.io/esptool-js/) (Chrome/Edge) an Adresse `0x0`
flashen oder mit `esptool.py --chip esp32 write_flash 0x0 dmx-controller-<version>-komplett.bin`.
Danach weiter mit Schritt 3.

### Updates
- **Von GitHub:** Seite **Update** (`/update`, Login `admin` / `dmxupdate`) zeigt die installierte
  Version und sucht nach einem neuen Release. **Installieren** startet den Controller in einen
  Update‑Modus: Er lädt Firmware und Oberfläche selbst von GitHub (Internet nötig) und startet
  danach neu. Licht und Musik stehen dabei etwa eine Minute still. Die Versionsnummer steht auch
  auf der Seite **System**.
- **Datei hochladen:** auf derselben Seite `firmware.bin` bzw. `littlefs.bin` (aus
  `.pio/build/esp32dev/` oder einem Release).
- **PlatformIO per WLAN:** Umgebung `esp32dev_ota` wählen und **Upload** ausführen.
- Die Einstellungen liegen im NVS‑Speicher und bleiben bei Updates erhalten. Die Update‑Seite
  lädt vorher automatisch ein Backup herunter.
- **Firmware und Dateisystem immer zusammen** aktualisieren (PlatformIO macht das automatisch).
- **Speicheraufteilung:** Das Projekt nutzt eine eigene Partitionstabelle (`partitions.csv`,
  größere App‑Bereiche). Ab v1.0 ist sie auf jedem Controller, Updates per WLAN gehen normal.
  Ein Controller, der noch die alte Standard‑Aufteilung hat, braucht **einmal USB**: Die heutige
  Firmware passt nicht mehr in deren App‑Bereich (PlatformIO bricht dann mit einem Hinweis ab).
  `komplett.bin` per USB ab Adresse 0x0 löscht dabei auch Einstellungen und Tasten – vorher auf
  der Update‑Seite ein Backup laden.

> **Sicherheit:** Update‑Login (`dmxupdate`) und Hotspot‑Passwort (`12345678`) sind nur
> Werkseinstellungen und stehen öffentlich im Quellcode. Auf der Seite **System** unter
> **Zugang & Passwörter** eigene setzen. Für den Upload per WLAN aus PlatformIO das neue
> Update‑Passwort in eine Datei `platformio_local.ini` eintragen (wird nicht ins Repo übernommen):
> ```ini
> [env:esp32dev_ota]
> upload_flags = --auth=DEIN_PASSWORT
> ```
> Für die Bedienung lässt sich dort außerdem ein Passwortschutz einschalten.
> Fremde Webseiten können den Controller nicht steuern: API‑Aufrufe brauchen den Header `X-DMX`,
> den nur die eigenen Seiten mitsenden (eigene Skripte z. B. mit `curl -H "X-DMX: 1" …`).
> **Passwort vergessen?** Beim Einschalten einen Tap‑Taster (ab Werk GPIO 14) gedrückt halten – das schaltet
> den Passwortschutz aus und setzt Update‑ und Hotspot‑Passwort auf Werkseinstellung zurück.

---

## 📖 Bedienung im Überblick

| Seite | Inhalt |
|---|---|
| **Live** | Live‑Status, Effekte, Presets, Master‑Leiste mit Strobe/Blackout/Nebel; einklappbar: Farbe, Tempo, Audio & Drop, Palette, Gruppen, Automatik, Cue‑Liste |
| **Tasten** | 16 frei belegbare Tasten mit Licht‑Aktion und Raumlicht; Master‑Leiste mit Strobe/Blackout |
| **Lampen** | Lampen und Lampentypen, Vorlagen, Adressbelegung, Nebelmaschine |
| **Moving Head** | Joystick, Punkt A/B, BPM‑Automatik, Bewegungsmuster, Positionen, Gobo & Co. (nur mit Moving Head) |
| **Lauflicht** | Editor für eigene Lauflichter |
| **Monitor** | Gesendete DMX‑Werte live, Kanaltest, Auslastung der beiden Cores |
| **System** | WLAN, Passwörter, Zeitplan, Art‑Net/sACN, Synchronisation, MQTT / Home Assistant, Display, Taster, Version |
| **Update** | Update von GitHub, Firmware/Dateisystem hochladen, Backup & Wiederherstellung |

Ausführlich: [Handbuch](docs/manual/Handbuch.md).

### Art‑Net / sACN
Auf der Seite **System** einschalten und das Universum wählen. Universum 1 entspricht
Art‑Net‑Universum 0 bzw. sACN‑Universum 1 (wie in QLC+ angezeigt). Solange Daten kommen,
steuert der PC die Lampen; 3 s nach dem letzten Paket übernehmen wieder die Effekte.

### MQTT / Home Assistant
Broker auf der Seite **System** eintragen. Home Assistant findet den Controller automatisch als
Licht (an/aus = Blackout, Helligkeit = Master, Farbe, Effekte), Preset‑Auswahl und BPM‑Sensor.
Dazu kommen ein Knopf je belegter Einrast‑Taste und der Sensor „Aktive Taste“. Tasten mit
Raumlicht‑Wert senden `{"brightness": N}` an `<Topic>/room` – die passende Automation steht in
[docs/home-assistant-raumlicht.md](docs/home-assistant-raumlicht.md) und auf der Tasten‑Seite.

### Mehrere Controller
Auf der Seite **System** einen Controller als **Master**, die anderen als **Slave** einstellen
(gleiche Gruppe, gleiches WLAN). Die Slaves übernehmen Beat, Effekt, Farben und Drops.

---

## 🧩 Projektstruktur

| Datei | Aufgabe |
|---|---|
| `src/main.cpp` | Start, Effekt‑Task, Auto‑Show, Cue‑Liste, Standby, Nebel |
| `src/audio.cpp` | Mikrofon, FFT, Einmessen, Spektrum |
| `src/beat.cpp`, `src/fft_mag.cpp` | Kick, Tempo, Taktuhr, Drops (ohne Arduino, auch auf dem PC testbar); FFT über esp‑dsp |
| `src/btrack.cpp` | Beat‑Phase nach BTrack (Adam Stark, Queen Mary University of London), portiert |
| `src/effects.cpp` | Alle Effekte, Palette, Lauflichter, Drop‑Reaktionen |
| `src/dmx.cpp` | DMX‑Ausgabe (eigener Task), Übergänge, Moving‑Head‑Bewegung |
| `src/state.cpp` | Zustand, Speichern/Laden im NVS, Presets, Backup |
| `src/pads.cpp` | Tasten‑Seite: Belegung, Einrasten/Halten, Raumlicht |
| `src/pins.cpp` | Pin‑Belegung: Werkseinstellung, Prüfung, Notausgang |
| `src/web*.cpp` | Webserver, WebSocket und Web‑API |
| `src/netinput.cpp` | Art‑Net / sACN |
| `src/sync.cpp` / `src/mqtt.cpp` | ESP‑NOW‑Synchronisation / MQTT & Home Assistant |
| `src/display.cpp`, `buttons.cpp`, `schedule.cpp`, `wifi.cpp`, `ota.cpp` | Display, Taster, Zeitplan, WLAN, Updates |
| `src/github_update.cpp` | Update direkt von GitHub (Update‑Modus nach Neustart) |
| `data/` | Web‑Oberfläche (HTML, CSS, JavaScript, Übersetzungen) |
| `docs/manual/` | Handbuch (Deutsch/Englisch) mit Screenshots |
| `tools/test_pads.py`, `tools/test_pins.py` | Gerätetests (laufen gegen einen echten Controller) |
| `tools/pins_test.cpp` | Tests der Pin‑Prüfung auf dem PC (g++) |
| `tools/beat_test.cpp`, `tools/beat_synth.cpp` | Tests der Beat‑/Drop‑Erkennung auf dem PC mit erzeugten Testsignalen (g++) |
| `tools/test_beat.py` | Gerätetest Rechenzeit der Audio‑Auswertung |

Die Arbeit ist auf beide Kerne verteilt: **Core 0** übernimmt WLAN, Audio‑Analyse und Display,
**Core 1** DMX‑Ausgabe, Webserver und Effekte.

### Bibliotheken
SparkFun DMX, arduinoFFT, ESPAsyncWebServer / AsyncTCP, ArduinoJson, Adafruit SSD1306, PubSubClient;
der Beat‑Tracker‑Kern ist eine Portierung von [BTrack](https://github.com/adamstark/BTrack) (GPL‑3.0)

## 📄 Lizenz

GNU General Public License v3.0 – siehe [LICENSE](LICENSE). Enthält eine Portierung von BTrack
© 2008–2014 Queen Mary University of London (Adam Stark), ebenfalls GPL‑3.0.
