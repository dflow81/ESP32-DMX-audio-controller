# Tasten-Seite Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eigene Seite mit 16 frei belegbaren Tasten (Licht-Aktion + Raumlicht-Wert über MQTT/Home Assistant), Logik im Controller.

**Architecture:** Neues Modul `pads` im Controller hält die Belegung (gespeichert als eigener NVS-Teil im bestehenden Config-Speicher) und führt Tastendrücke aus – aus dem Web (`/api/pad`) und aus Home Assistant (MQTT `pad/set`). Halte-Tasten sichern den Zustand per `capturePreset` und stellen ihn beim Loslassen oder nach 600 ms ohne Keepalive wieder her (im Effekt-Task). Raumlicht geht als nicht-retained MQTT-Nachricht raus; Home Assistant dimmt per Automation.

**Tech Stack:** ESP32 Arduino 2.0.17 (PlatformIO `esp32dev`), ESPAsyncWebServer 3.6, ArduinoJson 7, PubSubClient (vorhandenes `mqtt.cpp`), reines HTML/JS (`data/`), Python 3 für Gerätetests.

**Spec:** `docs/superpowers/specs/2026-12-12-tasten-seite-design.md`

## Global Constraints

- Sprache der Oberfläche Deutsch, jede neue sichtbare Zeichenkette auch in `data/i18n.js` (EN).
- 16 Tasten (4 × 4), Preset-Bezug **per Name**.
- Raumlicht-Werte: −1 = nicht ändern, 0 = Aus, 1–100 %.
- Raumlicht-Topic `<mqttTopic>/room`, Payload `{"brightness":N}`, **nicht retained**.
- Halte-Keepalive: Browser alle 250 ms, Controller lässt nach **600 ms** ohne Signal los.
- Strobe und Blitz **nur halten**; Cue-Liste und Auto-Show **nur einrasten** (Q18 c).
- Licht-Aktion (eingerastet, außer Cue/Auto-Show) stoppt Cue-Liste und schaltet Auto-Show **dauerhaft** aus (Q17 a).
- Sync-Slave mit Empfang (`state.syncReceiving`) oder PC-Steuerung (`netInputActive()`): Licht-Aktionen abweisen, Raumlicht trotzdem senden.
- Jeder Tastendruck setzt `state.userTouched = true; state.lastUserMs = millis();`.
- Alle `state`-Zugriffe unter `StateLock` (nicht rekursiv – nie verschachteln).
- Commits: `git -c user.name="David Wolf" -c user.email="davidwolf@gmx.de" commit`, Nachricht deutsch, endet mit `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Nie `.vscode/*` committen. Kein Tag/Release.
- Vor jedem Aufspielen auf den Controller (192.168.178.163, USB `/dev/ttyUSB0`) Bescheid sagen; danach `/api/scheduleOverride?on=1` setzen.

## Review Focus

1. **Handy schläft beim Halten ein / WLAN reißt ab** → nach ≤ 600 ms ist der alte Zustand zurück (Task 3: `hold_timeout_restores`).
2. **Preset umbenannt oder gelöscht, Taste zeigt noch darauf** → Taste tut nichts außer Raumlicht, Antwort 404 mit Hinweis, kein anderes Preset (Task 2: `missing_preset_is_refused`).
3. **Zwei Geräte bearbeiten gleichzeitig** → zweites Speichern mit altem `rev` bekommt 409, Belegung bleibt (Task 1: `stale_rev_409`).
4. **Ungültige Belegung per API** (Strobe als „einrasten“, Raum 250, Name 40 Zeichen, 17 Einträge) → wird beim Speichern korrigiert/abgeschnitten statt gespeichert wie gesendet (Task 1: `save_normalizes`).
5. **Neue Halte-Taste, während eine andere gehalten wird** → Wiederherstellung auf den Zustand *vor der ersten* (Task 3: `second_hold_restores_original`).

---

## File Structure

| Datei | Verantwortung |
|---|---|
| `include/pads.h` (neu) | `Pad`-Struktur, `PAD_COUNT`, Aktions-Enum, öffentliche Funktionen |
| `src/pads.cpp` (neu) | Normalisieren, JSON ⇄ Pads, Tastendruck einrasten/halten, Leucht-Ableitung, Hold-Timeout |
| `src/web_pads.cpp` (neu) | Routen `/pads`, `/api/pads`, `/api/savePads`, `/api/pad` |
| `include/state.h`, `src/state.cpp` | `state.pads`, `padRev`, `lastRoomSent`, `manualFlashUntil`; NVS-Teil „pads“, Backup |
| `src/main.cpp`, `src/effects.cpp`, `src/dmx.cpp` | Blitz-Ausgabe, `handlePadHold()` im Effekt-Task |
| `src/mqtt.cpp`, `include/mqtt.h` | Raumlicht senden, HA-Knöpfe + Sensor, `pad/set` empfangen |
| `src/web.cpp`, `include/web_util.h` | `registerPadRoutes()` aufrufen |
| `data/pads.html` (neu), `data/app.js`, `data/i18n.js`, `data/style.css` | Seite, Menüeintrag „Tasten“ nach „Live“, Übersetzungen |
| `docs/home-assistant-raumlicht.md` (neu) | Automation zum Einfügen |
| `tools/test_pads.py` (neu) | Gerätetests (HTTP gegen 192.168.178.163) |

Tests: Das Projekt hat keine Unit-Test-Umgebung; jede Aufgabe testet gegen das Gerät mit `tools/test_pads.py <testname>` (Python 3, nur `urllib`, Header `X-DMX: 1`). Jeder Test stellt danach den Ausgangszustand wieder her (Belegung, aktives Preset/Effekt/Farbe, Blackout, Auto-Show). Build-Check jeder Aufgabe: `~/.platformio/penv/bin/pio run -e esp32dev` → `SUCCESS`.

---

### Task 1: Datenmodell, Speicherung, Belegungs-API

**Files:**
- Create: `include/pads.h`, `src/pads.cpp`, `src/web_pads.cpp`, `tools/test_pads.py`
- Modify: `include/state.h` (Felder, `CONFIG_BLOB_COUNT 6`), `src/state.cpp:311-345` (BLOB_PADS, splitConfigDoc, buildConfigDoc, Laden), `include/web_util.h`, `src/web.cpp` (Aufruf `registerPadRoutes()` nach `registerSystemRoutes()`)

**Interfaces:**
- Produces:
  - `#define PAD_COUNT 16`
  - `enum PadAction : uint8_t { PAD_NONE, PAD_PRESET, PAD_EFFECT, PAD_COLOR, PAD_STROBE, PAD_BLACKOUT, PAD_FLASH, PAD_CUE, PAD_AUTOSHOW };`
  - `struct Pad { String name; String color = "#4fc3f7"; bool hold = false; PadAction act = PAD_NONE; String param; int room = -1; };`
  - `ControllerState`: `Pad pads[PAD_COUNT]; volatile uint32_t padRev = 0; int lastRoomSent = -1; volatile unsigned long manualFlashUntil = 0;`
  - `void normalizePad(Pad &p);` – Strobe/Blitz → `hold=true`; Cue/Auto-Show → `hold=false`; `room` auf −1…100; Name ≤ 16, `param` ≤ 24 Zeichen; Farbe nicht `#rrggbb` → Standard.
  - `void padsToJson(JsonArray arr);` / `void padsFromJson(JsonArrayConst arr);` (Aktion als Text: `none|preset|effect|color|strobe|blackout|flash|cue|autoshow`; fehlende Einträge = leer; > 16 ignoriert; jeder Eintrag `normalizePad`)
  - `bool padUsed(const Pad &p)` → `act != PAD_NONE || room >= 0`
  - `void registerPadRoutes();` (in `web_util.h` deklariert)
  - JSON-Felder je Taste: `name, color, hold, act, param, room`
- NVS: neuer Schlüssel `"pads"` (Inhalt `[...]`), Schreibreihenfolge vor `config`; im Backup-Export als `doc["pads"]` enthalten, beim Restore übernommen.

- [ ] **Step 1: Tests schreiben** (`tools/test_pads.py`, Funktionen `get_empty`, `save_roundtrip`, `stale_rev_409`, `save_normalizes`, `survives_restart`)
  - `get_empty`: `GET /api/pads` → 200, `len(pads)==16`, Felder vorhanden, `rev` Zahl.
  - `save_roundtrip`: Taste 1 `{"name":"Party","color":"#ff00aa","hold":false,"act":"preset","param":"2","room":20}` mit aktuellem `rev` speichern → 200; erneut lesen → genau diese Werte, `rev` um 1 höher.
  - `stale_rev_409`: Speichern mit `rev-1` → 409; Belegung unverändert.
  - `save_normalizes`: `act:"strobe",hold:false` → gelesen `hold==True`; `room:250` → `100`; Name 40 Zeichen → 16; 17 Einträge → 16.
  - `survives_restart`: nach `save_roundtrip` 6 s warten (Autosave), Controller per USB neu starten (`~/.platformio/penv/bin/python -m esptool --port /dev/ttyUSB0 read_mac` setzt ihn zurück; es gibt keine Neustart-Route), auf `/api/version` warten → gleiche Belegung.
  - Am Ende jeweils Originalbelegung zurückspeichern.
- [ ] **Step 2: Laufen lassen, Fehlschlag sehen** – `python3 tools/test_pads.py get_empty` → 404.
- [ ] **Step 3: Implementieren** – Modell/Normalisierung in `pads.cpp`; NVS-Teil analog zu presets/cues (`BLOB_PADS`, Schlüssel `"pads"`, Laden in `readConfigFromNVS`); Routen: `GET /api/pads` → `{"pads":[…],"rev":padRev}` (unter `StateLock`), `POST /api/savePads` (Body über `collectBody`, `rev`-Vergleich → 409 „Die Tasten wurden inzwischen geändert – bitte neu laden“, sonst übernehmen, `padRev++`, `markStructureChanged()`); `GET /pads` liefert `/pads.html` via `sendWebFile` (Datei folgt in Task 5).
- [ ] **Step 4: Bauen, per USB aufspielen (vorher ankündigen), Tests laufen lassen** – alle fünf PASS.
- [ ] **Step 5: Commit** – „Tasten: Belegung speichern und laden“.

### Task 2: Einrast-Tasten ausführen + Leucht-Anzeige

**Files:**
- Modify: `include/pads.h`, `src/pads.cpp`, `src/web_pads.cpp`, `tools/test_pads.py`

**Interfaces:**
- Consumes: Task 1.
- Produces:
  - `enum PadResult { PAD_OK, PAD_BAD, PAD_MISSING, PAD_LOCKED };`
  - `PadResult padPress(int n);` (n = 0…15, Aufrufer hält `StateLock`; für Halte-Tasten → `PAD_BAD`)
  - `bool padLit(const Pad &p);` (Aufrufer hält `StateLock`)
  - `void (*padRoomHook)(int brightness)` – Zeiger, den `mqtt.cpp` in Task 4 setzt; `nullptr` = MQTT aus. Wird von `padPress` mit dem Raumwert aufgerufen und setzt `state.lastRoomSent`.
  - Route `GET /api/pad?n=1..16&a=press` → 200 OK · 400 (ungültig/Halte-Taste) · 404 „Preset … fehlt“ · 409 „Licht wird gerade von außen gesteuert (Sync/PC) – nur das Raumlicht wurde geschaltet“.
  - `GET /api/pads` zusätzlich: `lit:[16 bool]`, `room` (= `lastRoomSent`), `mqtt` (= `state.mqttConnected`), `locked` (bool).
- Verhalten je Aktion (eingerastet): Preset → `applyPreset(findPreset(param), true)`; Effekt → wie `/api/setEffect` (`fadeRequest` bei Wechsel, `activePreset=-1`); Farbe → wie `/api/setColor` (Farbe + Effekt `static`); Blackout → umschalten; Cue → wie `/api/cue?action=start|stop` umschalten; Auto-Show → `autoShow` umschalten. Preset/Effekt/Farbe stoppen vorher `cueRunning` und setzen `autoShow=false`. Reihenfolge: zuerst Raumlicht (`room>=0`), dann Licht-Aktion (gesperrt → `PAD_LOCKED`, Raumlicht ist trotzdem raus). Immer `userTouched`/`lastUserMs`.
- `padLit`: Preset → `activePreset == findPreset(param)` (≥ 0); Effekt → `currentEffect == param`; Farbe → `currentEffect=="static"` und RGB gleich; Blackout/Cue/Auto-Show → Zustand; nur Raum → `lastRoomSent == room`; Halte-Tasten → nur während gehalten (Task 3).

- [ ] **Step 1: Tests schreiben** – `press_preset_lights` (Taste mit vorhandenem Preset → `lit[n]` true, `/api/status` `preset` passt), `press_effect_radio` (zwei Effekt-Tasten nacheinander → nur die zweite leuchtet), `press_blackout_toggles` (zweimal → `blackout` an, dann aus), `press_stops_autoshow` (Auto-Show an, Preset-Taste → `getConfig.autoShow == false`), `missing_preset_is_refused` (Preset-Name „gibtsnicht“ → 404, `activePreset` unverändert), `room_only_press` (nur `room:30` → 200, `room == 30`, Licht unverändert), `hold_pad_press_is_400`. Zustand danach zurücksetzen.
- [ ] **Step 2: Fehlschlag sehen** – `a=press` → 404 (Route fehlt).
- [ ] **Step 3: Implementieren** – `padPress`, `padLit`, Route, Felder in `/api/pads`.
- [ ] **Step 4: Bauen, aufspielen, Tests** → alle PASS.
- [ ] **Step 5: Commit** – „Tasten: einrasten, Leuchtanzeige, Auto-Show/Cue stoppen“.

### Task 3: Halte-Tasten + Blitz

**Files:**
- Modify: `include/pads.h`, `src/pads.cpp`, `src/web_pads.cpp`, `src/main.cpp:258-270` (Blitz-Zweig nach Strobe), `src/effects.cpp` (`effectManualFlash()` neben `effectManualStrobe`), `include/effects.h`, `src/dmx.cpp:314-316`, `tools/test_pads.py`

**Interfaces:**
- Consumes: Task 1–2.
- Produces:
  - `PadResult padHold(int n, bool down);` – `down=true`: erster Aufruf sichert `capturePreset("")`, `blackout`, `lastRoomSent`, `activePreset`, wendet Aktion an (Preset/Effekt/Farbe ohne Persistenz, Blackout an, Strobe → `manualStrobeUntil`, Blitz → `manualFlashUntil`, Raum senden); weitere Aufrufe mit gleichem n verlängern nur (`holdUntil = millis()+600`, Strobe/Blitz-Timer mit). Andere Taste während Halten → Aktion wechseln, **Sicherung bleibt die erste**. `down=false` → wiederherstellen.
  - `void handlePadHold();` – im Effekt-Task unter `StateLock` aufrufen (direkt nach `applySyncFromMaster()`); bei Ablauf wie `padHold(n,false)`.
  - `void effectManualFlash();` – alle Lampen `fxColor(i,255,255,255,255)` über `useAllFixtures()`.
  - Route `a=down|keep|up` (keep = down mit gleichem n).
  - `/api/pads`: `held` = gehaltene Taste (1–16) oder 0; `lit[held-1] = true`.
- Wiederherstellen: `applyPresetData(snapshot,false)`, `activePreset` zurück, `blackout` zurück, Strobe/Blitz-Timer 0, Raum nur wenn die Taste ihn gesetzt hat **und** vorher `lastRoomSent >= 0` (dann diesen Wert erneut senden). Halte-Tasten stoppen weder Cue-Liste noch Auto-Show und lösen kein Autosave aus.
- DMX-Ausgang (`dmx.cpp`): Blitz zählt wie Strobe gegen Blackout (`flashing` hebt Blackout auf), **nicht** gegen die Zeitplan-Dunkelheit: `dark = (state.blackout && !strobing && !flashing) || (scheduleDark && !strobing)`. Blitz unabhängig vom Master: im Blitz-Fall `applyMaster`/Pegel-Dimmen für dimmbare Kanäle überspringen.
- Main-Effekt-Zweig: `if (strobing) … else if (flashing) { cancelFade(); effectManualFlash(); } else if (dropReaction) …`; ebenso im `netInputActive()`-Zweig nicht (Licht gesperrt).

- [ ] **Step 1: Tests schreiben** – `hold_effect_restores` (down → Effekt anders, `held`; up → Effekt/Farbe wie vorher), `hold_timeout_restores` (down, 1,2 s warten ohne keep → Zustand wie vorher, `held==0`), `hold_keepalive_keeps` (down + keep alle 250 ms für 1,5 s → noch gehalten), `second_hold_restores_original` (down A, down B, up B → Zustand vor A), `hold_blackout` (Blackout-Halte-Taste: während `blackout` true, danach false), `hold_flash_status` (Blitz: während gehalten `held` gesetzt; danach Effekt unverändert). Zustand zurücksetzen.
- [ ] **Step 2: Fehlschlag sehen** – `a=down` → 400.
- [ ] **Step 3: Implementieren.**
- [ ] **Step 4: Bauen, aufspielen, Tests** → alle PASS; zusätzlich Sichtprüfung durch David: Blitz ist weiß und voll hell, Strobe blinkt.
- [ ] **Step 5: Commit** – „Tasten: halten mit Rückkehr, Blitz“.

### Task 4: MQTT – Raumlicht, HA-Knöpfe, aktive Taste

**Files:**
- Modify: `src/mqtt.cpp`, `include/mqtt.h`, `src/pads.cpp` (Hook-Aufruf), `tools/test_pads.py`
- Create: `docs/home-assistant-raumlicht.md` (Automation exakt aus der Spec, Abschnitt „Raumlicht über MQTT“, plus 3 Sätze Einrichtung)

**Interfaces:**
- Consumes: `padRoomHook`, `padPress`, `padLit`, `padUsed`, `state.pads`.
- Produces:
  - `mqtt.cpp` setzt in `setupMqtt()` `padRoomHook` auf eine Funktion, die den Wert nur vormerkt (`pendingRoom`, atomar); der MQTT-Task publiziert `{"brightness":N}` auf `<topic>/room`, **retain=false**. Nicht verbunden → Wert verwerfen.
  - Discovery: je Einrast-Taste mit `padUsed` → `homeassistant/button/<deviceId>_pad<N>/config` `{name, unique_id:"<deviceId>_pad<N>", command_topic:"<topic>/pad/set", payload_press:"<N>", availability_topic:"<topic>/status", device}`; sonst leerer retained Payload auf dieses Topic. Sensor „Aktive Taste“: `homeassistant/sensor/<deviceId>_pad/config`, `state_topic "<topic>/pad"` (retained, Name der ersten leuchtenden Einrast-Taste oder `–`).
  - Discovery neu senden, wenn sich `state.padRev` ändert (wie heute bei Preset-Namen).
  - `subscribe("<topic>/pad/set")`; `onMessage`: Zahl 1–16 → unter `StateLock` `padPress(n-1)` (Halte-Tasten ignorieren).
- [ ] **Step 1: Test schreiben** – `mqtt_room` in `tools/test_pads.py`: kleiner MQTT-3.1.1-Client mit `socket` (CONNECT ohne Login, SUBSCRIBE `dmxcontroller/room`), dann Raum-Taste drücken → Nachricht `{"brightness":30}` innerhalb 3 s, Retain-Flag 0. Lehnt der Broker 192.168.178.127 anonyme Verbindungen ab: Test meldet SKIP, Prüfung manuell durch David in HA (MQTT-Integration → „Auf Topic hören“).
- [ ] **Step 2: Fehlschlag sehen** (keine Nachricht).
- [ ] **Step 3: Implementieren.**
- [ ] **Step 4: Bauen, aufspielen, Test** → PASS oder SKIP; David prüft in HA: Knöpfe erscheinen, „Drücken“ löst die Taste aus, Sensor zeigt Namen.
- [ ] **Step 5: Commit** – „Tasten: Raumlicht und Knöpfe für Home Assistant“.

### Task 5: Tasten-Seite

**Files:**
- Create: `data/pads.html`
- Modify: `data/app.js` (PAGES: `["pads","/pads","Tasten"]` nach `home`), `data/i18n.js`, `data/style.css`, `tools/test_pads.py` (nur Hilfsfunktion zum Anlegen einer Beispielbelegung)

**Interfaces:**
- Consumes: `/api/pads`, `/api/savePads`, `/api/pad`, `api()`, `toast()`, `watchRev()` aus `app.js`.
- Aufbau (Spec „Aussehen“): Kopf „Tasten“ + Knopf „Bearbeiten/Fertig“; Raster `grid-template-columns: repeat(4, 1fr)`, Tasten quadratisch (`aspect-ratio: 1`), Name groß, darunter klein Raumwert („20 %“, „Aus“) und ⏺ für Halten; freie Taste gestrichelt mit „+“ (nur im Bearbeiten-Modus sichtbar beschriftet); aktive Taste mit ihrer Farbe gefüllt, sonst farbiger Rand. Fußzeile: „Raumlicht: zuletzt X · MQTT verbunden/nicht verbunden“; Hinweis bei `locked`.
- Bedienung: Einrast-Taste `pointerup` → `a=press`; Halte-Taste `pointerdown` → `a=down`, alle 250 ms `keep`, `pointerup/leave/cancel` + `blur` → `up` (Muster `setupStrobeButton` in `index.js`); Kontextmenü unterdrücken.
- Zustand: `GET /api/pads` alle 1000 ms, solange sichtbar (In-flight-Schutz wie `pollBusy`).
- Bearbeiten: Taste antippen → Bereich unter dem Raster: Name (max 16), Farbe (`<input type=color>`), Verhalten (Einrasten/Halten; bei Strobe/Blitz/Cue/Auto-Show fest und ausgegraut), Aktion (Auswahl), Parameter (Preset-Liste aus `/api/presets` mit „(fehlt)“, Effektliste aus `/api/getConfig`/`effects` wie `index.js`, Farbe), Raumlicht (nicht ändern / Aus / Regler 1–100), Knöpfe „Übernehmen“, „Taste leeren“. Speichern sendet alle 16 + `rev`; 409 → `confirm` „neu laden?“. Aufklappbarer Hinweis „Raumlicht in Home Assistant einrichten“ mit der Automation aus `docs/home-assistant-raumlicht.md` (Topic = aktuelles `mqttTopic`).
- Eigene Namen `data-noi18n`.
- [ ] **Step 1: Prüfplan** – Screenshots über den Prüf-Proxy (`/tmp/claude-1000/s/859192707424/proxy2.py`, Firefox headless, 430 px und 1300 px) von `/pads` mit Beispielbelegung, im Bearbeiten-Modus und mit Halte-Taste; keine JS-Fehler-Banner; `node --check` für eingebettetes Script (extrahiert).
- [ ] **Step 2: Implementieren.**
- [ ] **Step 3: Dateisystem per USB aufspielen (ankündigen), Screenshots ansehen, Beispielbelegung danach entfernen** (Originalbelegung wiederherstellen).
- [ ] **Step 4: David probiert auf dem Handy** (Einrasten, Halten, Bearbeiten, Raumlicht).
- [ ] **Step 5: Commit + Push ohne Tag** – „Tasten-Seite“.
