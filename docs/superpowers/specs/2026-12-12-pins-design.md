# Pins in der Oberfläche einstellen

Stand: 12.12.2026 · Entscheidungen im Gespräch mit David (Q1–Q12, „wie vorgeschlagen“ mit den
unten genannten Abweichungen)

## Wozu

Heute stehen alle Pins fest im Code (Mikrofon, Display, DMX, Taster). Wer ein anderes ESP32‑Board
oder eine andere Verdrahtung nutzt, muss die Firmware selbst ändern und bauen. Ziel: Pins in der
Web‑Oberfläche wählen – für Davids eigenen Aufbau (NodeMCU‑32S auf einer Trägerplatine mit Mikrofon
und MAX485) und für Nachbauer mit anderen Boards. Ohne Display sollen dessen Pins für Taster frei
werden, und Taster sollen mehr können als heute (u. a. Tasten der Tasten‑Seite auslösen).

Gelungen ist es, wenn jemand mit einem anders verdrahteten klassischen ESP32 die fertige Firmware
aus dem Release flasht, auf der Seite System seine Pins einträgt und alles läuft – ohne PlatformIO.

## Ziele

- Neuer Bereich **„Anschlüsse (Pins)“** auf der Seite **System** (ersetzt die feste Taster‑Tabelle):
  - **Mikrofon (I2S):** WS, SCK, SD. Mikrofon ist immer vorhanden (kein Abschalter, Q12).
  - **DMX:** TX und Enable; Enable darf „keiner“ sein (RS485‑Module mit automatischer Richtung).
    Kein RX (die Firmware empfängt kein DMX, Q7).
  - **Display:** Schalter **„Display vorhanden“** plus SDA/SCL. Aus → I2C wird nicht gestartet, die
    beiden Pins sind frei (Q4).
  - **Taster:** Liste mit **bis zu 8** Einträgen, je **Pin + Funktion** (Q3 b, Q11):
    Strobe (halten) · Blackout an/aus · Nebel (halten) · Tap‑Tempo · nächstes Preset ·
    vorheriges Preset · Blitz (halten) · Auto‑Show an/aus · Taste 1–16 der Tasten‑Seite
    (Einrast‑Tasten auf Druck, Halte‑Tasten solange gedrückt).
- **Werkseinstellung = heutige Belegung:** Mikrofon WS 5 / SCK 18 / SD 19, DMX TX 32 / EN 33,
  Display an mit SDA 22 / SCL 21, Taster 25 Strobe, 26 Blackout, 27 Nebel, 14 Tap, 13 nächstes Preset.
  Bestehende Geräte verhalten sich nach dem Update genau wie vorher.
- **Nur sichere Pins wählbar (Q5):** 4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33.
  Zusätzlich **34–39** nur für Mikrofon‑SD und Taster, mit Hinweis „nur Eingang, externer
  Pull‑up‑Widerstand nötig“. Hat das Board PSRAM (`psramFound()`), entfallen 16 und 17 (Q8).
  Nie angeboten: 0, 1, 2, 3, 6–11, 12, 15.
- **Keine Doppelbelegung:** Seite markiert Konflikte rot und speichert nicht; der Controller prüft
  beim Speichern erneut (400 mit Text). Display‑Pins zählen nur, wenn „Display vorhanden“ an ist.
- **Speichern** braucht das Update‑Login, über den Hotspot nicht (wie WLAN ändern, Q6; siehe unten) und
  **startet den Controller neu** (Text vorher: „Der Controller startet neu, das Licht ist kurz aus“).
- **Backup (Q9 a):** Pins sind im Backup enthalten (Nachvollziehbarkeit), beim **Wiederherstellen
  behält das Gerät seine eigenen Pins** – wie WLAN und Passwörter.
- **Notausgang (Q10, Q13):** Beim Einschalten gilt jeder Taster mit Funktion **„Tap“** als Notausgang
  (gedrückt → Passwortschutz aus, Update‑/Hotspot‑Passwort zurück); Details unten. Knopf **„Pins auf Werkseinstellung“** (mit Nachfrage, Login,
  Neustart).
- Handbuch (DE/EN, Kapitel System + Taster) und README (Pinbelegung = Werkseinstellung, jetzt
  änderbar) anpassen.

## Nach der Prüfung festgelegt

- **Notausgang (David, Q13 wie vorgeschlagen):** Als Notausgang zählen nur Taster mit Funktion
  „Tap“ auf Pins mit internem Pull‑up (nicht 34–39). Gibt es keinen, gilt GPIO 14 **nur, wenn 14 sonst
  nicht belegt ist** (weder Taster noch Mikrofon/DMX/Display). Sonst gibt es keinen Notausgang; die
  Seite warnt deutlich („Kein Notausgang belegt – lege einen Tap‑Taster an“). Rettung dann über den
  Hotspot: „Pins auf Werkseinstellung“ → 14 ist wieder Tap.
- **Ungültige gespeicherte Belegung (Builder‑Call):** Ist beim Laden irgendein Teil ungültig
  (erlaubte Pins, Doppelbelegung, PSRAM), wird die **gesamte** Pin‑Belegung auf Werkseinstellung
  gesetzt – nie teilweise, damit keine neuen Konflikte entstehen.
- **Login (Builder‑Call):** Speichern und „Pins auf Werkseinstellung“ wie WLAN ändern:
  `addressOk && (viaHotspot || adminLoginOk)` – über den Hotspot ohne Login (Rettungsweg).
- **DMX RX (Builder‑Call):** SparkFunDMX bekommt RX = −1 (heute 16), damit 16 wirklich frei ist;
  `enPin` −1 = ohne Enable.

## Nicht‑Ziele

- Andere Chips (ESP32‑S2/S3/C3) – brauchen eigene Firmware‑Builds (Q8).
- DMX‑Eingang (RX), anderes Display als SSD1306 128×64 per I2C, andere Mikrofone als I2S.
- Pins ohne Neustart umschalten.
- Mehr als 8 Taster, Doppelklick/Langdruck‑Funktionen.

## Anti‑Ziele

- Ein Update ändert die Belegung eines bestehenden Geräts (fehlende Pin‑Einstellung = Werkseinstellung).
- Ein Backup eines anderen Geräts legt dieses Gerät lahm.
- Die Oberfläche bietet einen Pin an, der den Controller abstürzen oder nicht mehr starten lässt.
- Der Notausgang ist nach dem Verlegen des Tap‑Tasters nicht mehr erreichbar.

## Ansätze

- **Gewählt: Pins in der Config speichern, beim Start anwenden, Speichern → Neustart.** I2S‑Treiber,
  I2C und DMX‑UART sind auf dem ESP32 nur beim Start sauber einzurichten; der Webserver/WLAN braucht
  keine dieser Pins, die Seite bleibt also auch bei falscher Belegung erreichbar.
- Verworfen: Umschalten zur Laufzeit (Treiber stoppen/neu starten, während Audio‑ und Effekt‑Task
  laufen) – deutlich aufwendiger und fehleranfällig, Nutzen gering (Pins ändert man selten).
- Verworfen: Board‑Profile zum Auswählen statt Einzelpins – deckt eigene Platinen nicht ab.

## Technik (Rahmen)

- Datenmodell in `state`: `PinConfig { int micWs, micSck, micSd, dmxTx, dmxEn /* -1 = keiner */;
  bool displayOn; int sda, scl; ButtonCfg buttons[8] /* pin -1 = leer, Funktion, Taste 1–16 */ }`.
  Gespeichert im Config‑JSON als Objekt `"pins"` (Teil des Blobs `config`); fehlt es → Werkseinstellung.
- Prüfung zentral in der Firmware (eine Funktion, von Route und Laden genutzt): erlaubte Pins je Rolle,
  keine Doppelbelegung, PSRAM. Ungültige gespeicherte Werte beim Laden → Werkseinstellung für diesen
  Teil + Hinweis in der Seriellen Ausgabe.
- Routen: `GET /api/pins` → aktuelle Belegung + erlaubte Pins je Rolle + `psram`;
  `POST /api/pins` (JSON, Login wie `saveWifi`: `wifiChangeAllowed`) → prüfen, speichern, Neustart über `scheduleRestart`;
  `POST /api/pins?reset=1` (oder eigene Route) → Werkseinstellung + Neustart.
- Verwender: `audio.cpp` (i2s_pin_config), `display.cpp` (Wire.begin nur bei displayOn), `dmx.cpp`
  (txPin/enPin, Enable −1 = ohne), `buttons.cpp` (Liste aus Config statt Makros; neue Aktionen
  vorheriges Preset, Blitz über `manualFlashUntil`, Auto‑Show, Pad über `padPress`/`padHold`),
  `main.cpp` (Notausgang über alle Tap‑Taster, sonst 14).
- Oberfläche: `wifi.html` neuer aufklappbarer Bereich, Auswahllisten aus `/api/pins`,
  Konfliktanzeige, i18n EN.

## Dem Builder überlassen

- Genaue JSON‑Feldnamen, Layout des Bereichs, ob „Taster hinzufügen/entfernen“ oder 8 feste Zeilen.
- Ob die Pin‑Prüfung zusätzlich ein Test‑Werkzeug auf dem PC bekommt (Gerätetests wie
  `tools/test_pads.py` reichen).
