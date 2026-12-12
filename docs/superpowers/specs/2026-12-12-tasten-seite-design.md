# Tasten-Seite (frei belegbare Tasten + Raumlicht über Home Assistant)

Stand: 12.12.2026 · Entscheidungen im Gespräch mit David („alles wie empfohlen“, Q3 = a–f)

## Wozu

Party zu Hause: Mit **einem Tipper** soll eine Stimmung stehen – Lichtshow *und* Raumbeleuchtung.
Beispiel: „Party“ startet ein Preset und dimmt das Deckenlicht (über Home Assistant) auf 20 %,
„Chillen“ macht warmes Licht und Raumlicht 50 %. Vorbild ist ein Pult mit frei belegbaren
Tasten (Prinzip wie beim WolfMix, kein Nachbau seines Aussehens).

Gelungen ist es, wenn man das Handy aufmacht, eine große Taste drückt und der Raum stimmt –
ohne die Live-Seite zu brauchen, von jedem Gerät und auch per Home Assistant/Sprachbefehl.

## Ziele

- Eigene Seite **„Tasten“** im Menü (direkt nach „Live“), fürs Handy gebaut: **16 Tasten (4 × 4)**,
  füllt die Breite, große Flächen.
- Jede Taste hat:
  - **Name** und **Farbe** (frei wählbar; die aktive Taste leuchtet in ihrer Farbe),
  - **Verhalten**: *einrasten* oder *halten* (Halte-Tasten mit kleinem Symbol),
  - **eine Licht-Aktion** (optional): Preset · Effekt · Farbe · Strobe · Blackout · Blitz · Cue-Liste · Auto-Show,
  - **einen Raumlicht-Wert** (optional): „nicht ändern“ · „Aus“ · 1–100 %.
  - Eine Taste nur mit Raumlicht (ohne Licht-Aktion) ist erlaubt; eine ganz leere Taste ist „frei“.
- Belegung **im Controller** gespeichert (alle Geräte sehen dieselben Tasten), mit Schutz gegen
  gleichzeitiges Bearbeiten (wie bei der Lampenliste: 409 + Nachfrage).
- Belegen auf der Seite selbst über **„Bearbeiten“** → Taste antippen → Einstellungen.
- **Home Assistant**: Raumlicht-Signal per MQTT; jede belegte Einrast-Taste erscheint als Knopf in HA;
  der Controller meldet, welche Taste gerade aktiv ist.
- Fertige HA-Automation zum Einfügen wird mitgeliefert (Doku + Hinweis auf der Seite).

## Nicht-Ziele

- Mehrere Bänke/Seiten, frei wählbare Anzahl (später möglich).
- Mehrere Aktionen je Taste (Makros), mehrere Raumlicht-Bereiche, Farbe/Farbtemperatur fürs Raumlicht.
- Icons/Emoji-Auswahl (Emoji im Namen geht trotzdem).
- Direkte Ansteuerung einzelner Raumlampen (Zigbee2MQTT-Topics o. Ä.) – das macht HA.
- Physische Taster am Controller belegen.

## Anti-Ziele (wäre ein Fehlschlag, auch wenn es „funktioniert“)

- Eine Halte-Taste bleibt hängen (Handy geht beim Halten in Standby, WLAN reißt ab).
- Auto-Show oder Cue-Liste überschreiben eine gerade gedrückte Stimmung nach ein paar Sekunden.
- Home Assistant wiederholt nach einem eigenen Neustart alte Raumlicht-Befehle.
- Eine Taste löst ein *anderes* Preset aus, weil Presets umsortiert/gelöscht wurden.

## Verhalten im Detail

### Licht-Aktionen

| Aktion | Parameter | Einrasten | Halten |
|---|---|---|---|
| Preset | Preset-**Name** | Preset laden (wie Live-Seite) | Preset während des Haltens, danach vorheriger Zustand |
| Effekt | Effektname (inkl. eigene Lauflichter) | Effekt setzen | dto. |
| Farbe | #rrggbb | Farbe setzen, Effekt „Static“ (wie die Farbpunkte der Live-Seite) | dto. |
| Strobe | – | (nicht wählbar, Q18 c – kein Dauer-Strobe) | Strobe solange gedrückt (wie STROBE-Knopf) |
| Blackout | – | Ein/Aus | Blackout solange gedrückt |
| Blitz | – | (nicht sinnvoll → nur „halten“ wählbar) | alle Lampen voll weiß solange gedrückt |
| Cue-Liste | – | Start/Stopp | (nur „einrasten“ wählbar) |
| Auto-Show | – | Ein/Aus (gespeicherte Einstellung, wie auf der Live-Seite) | (nur „einrasten“ wählbar) |

- **Radio-Verhalten (Q11):** Preset-, Effekt- und Farb-Tasten verhalten sich wie Radioknöpfe:
  die passende leuchtet, erneutes Antippen ändert nichts. Blackout, Cue-Liste und Auto-Show
  schalten bei erneutem Tippen aus.
- **Welche Taste leuchtet, wird aus dem Zustand abgeleitet**, nicht gemerkt – dadurch stimmt die
  Anzeige auf allen Geräten, auch wenn auf der Live-Seite oder in HA etwas geändert wurde:
  - Preset-Taste: `activePreset` ist dieses Preset
  - Effekt-Taste: aktueller Effekt ist dieser (und kein Preset aktiv… → Builder: einfach Effektname vergleichen)
  - Farb-Taste: Effekt „static“ und Farbe gleich
  - Blackout/Cue-Liste/Auto-Show: jeweiliger Zustand an
  - Nur-Raumlicht-Taste: zuletzt vom Controller gesendeter Raumlicht-Wert ist ihrer
  - Halte-Tasten leuchten nur, solange sie gehalten werden.
- **Auto-Show und Cue-Liste (Q13, Q17 a):** Eine Licht-Aktion (außer Cue-Liste/Auto-Show selbst und
  Halte-Tasten) stoppt eine laufende Cue-Liste und **schaltet die Auto-Show aus** (gespeicherte
  Einstellung, genau wie heute beim Start der Cue-Liste; zurück per Live-Seite oder Auto-Show-Taste). Reine Raumlicht-Tasten stoppen nichts.
  Halte-Tasten stoppen nichts (sie sind vorübergehend); die Show läuft danach weiter.

### Halte-Tasten (Q10)

- Beim Drücken merkt sich der Controller den vollständigen Zustand (wie ein Preset:
  Effekt, Farbe, Tempo, Master, Gruppen, Palette, Effekt-Parameter → `capturePreset`) sowie
  Blackout/Strobe und den zuletzt gesendeten Raumlicht-Wert.
- Beim Loslassen wird genau das wiederhergestellt (`applyPresetData(snapshot, false)`), das
  Raumlicht nur, wenn die Taste es verändert hat und vorher schon ein Wert gesendet worden war.
- **Nicht hängen bleiben:** Der Browser sendet wie beim STROBE-Knopf alle 250 ms „noch gedrückt“;
  kommt 600 ms nichts, lässt der Controller selbst los. Es kann immer nur eine Halte-Taste
  gleichzeitig aktiv sein (eine zweite ersetzt die erste, Wiederherstellung auf den ursprünglichen Zustand).
- Halte-Tasten verändern nichts Gespeichertes (kein Autosave des Zwischenzustands).

### Raumlicht über MQTT (Q5 a, Q12, Q14 a)

- Topic **`<mqttTopic>/room`** (Standard `dmxcontroller/room`), Inhalt JSON
  `{"brightness": 0…100}` (0 = Aus), **nicht retained** – damit HA nach einem Neustart nichts wiederholt.
- Gesendet wird bei jedem Druck einer Taste mit Raumlicht-Wert (auch wenn der Wert gleich bleibt –
  so lässt sich eine von Hand verstellte Lampe zurückholen).
- Ist MQTT aus oder nicht verbunden: Licht-Aktion läuft trotzdem, die Seite zeigt einen Hinweis
  („Raumlicht: MQTT nicht verbunden“).
- Mitgelieferte HA-Automation (Beispiel, in `docs/` und als aufklappbarer Hinweis auf der Seite):

```yaml
alias: Raumlicht vom DMX-Controller
mode: restart
trigger:
  - platform: mqtt
    topic: dmxcontroller/room
action:
  - if: "{{ trigger.payload_json.brightness | int == 0 }}"
    then:
      - service: light.turn_off
        target: { entity_id: light.wohnzimmer }   # ← eigene Lampen eintragen
        data: { transition: 2 }
    else:
      - service: light.turn_on
        target: { entity_id: light.wohnzimmer }
        data:
          brightness_pct: "{{ trigger.payload_json.brightness | int }}"
          transition: 2
```

### Tasten in Home Assistant (Q15)

- Für jede belegte **Einrast**-Taste ein HA-Knopf per Discovery
  (`homeassistant/button/<geräte-id>_pad<N>/config`, Name = Tastenname,
  `command_topic` = `<mqttTopic>/pad/set`, `payload_press` = Tastennummer 1–16).
  Freie Tasten und Halte-Tasten: Discovery-Eintrag löschen (leerer retained Payload).
- Sensor „Aktive Taste“: `<mqttTopic>/pad` (retained), Inhalt = Name der leuchtenden
  Einrast-Taste oder „–“.
- Discovery wird nach dem Speichern der Belegung neu gesendet (wie heute bei geänderten Presets).

### Nach der Prüfung festgelegt

- **Blitz** (David: wie empfohlen): verhält sich wie der STROBE-Knopf, nur dauerhaft weiß statt
  blinkend – volle Helligkeit unabhängig vom Master, solange gehalten (gleicher Keepalive-Weg,
  gleicher Vorrang im DMX-Ausgang wie Strobe). Außerhalb der Zeitplan-Zeiten bleibt es dunkel.
- **Controller nicht „Herr“ über das Licht** (Sync-Slave oder PC-Steuerung Art-Net/sACN aktiv):
  Licht-Aktionen werden abgewiesen (Antwort mit Hinweis, Seite zeigt ihn), Raumlicht funktioniert.
  HA-Knöpfe bleiben bestehen (sie können dann nur das Raumlicht).
- **Tastendruck zählt als Bedienung** (`userTouched`, Web und MQTT): weckt aus dem Standby, und der
  Standby stellt später nicht den Zustand von vorher wieder her.

## Aussehen

```
┌─────────────────────────────┐
│ ESP32 DMX   Tasten   DE|EN ☰│
├─────────────────────────────┤
│ Tasten            [Bearbeiten]
│ ┌─────┐┌─────┐┌─────┐┌─────┐│
│ │Party││Chill││Disco││ ⏺  ││   aktive Taste: in ihrer Farbe
│ │ 20% ││ 50% ││     ││Blitz││   gefüllt, andere nur farbiger Rand
│ └─────┘└─────┘└─────┘└─────┘│   kleine Zeile: Raumlicht-Wert
│ ┌─────┐┌─────┐┌─────┐┌─────┐│   ⏺ = Halte-Taste
│ │ ... ││     ││ +   ││     ││   freie Taste: gestrichelt
│ └─────┘└─────┘└─────┘└─────┘│
│  (4 × 4)                    │
│ Raumlicht: zuletzt 20 % · MQTT verbunden
└─────────────────────────────┘
```

- Bearbeiten-Modus: Taste antippen → Feld darunter (oder Overlay) mit Name, Farbe, Verhalten,
  Licht-Aktion + Parameter (Auswahllisten aus vorhandenen Presets/Effekten, Farbwähler),
  Raumlicht (nicht ändern / Aus / Regler 1–100 %), „Taste leeren“, Speichern.
- Ein Preset, das es nicht mehr gibt, wird als „Name (fehlt)“ angezeigt; die Taste tut dann nichts
  außer dem Raumlicht und zeigt beim Drücken einen Hinweis.
- Die Seite übernimmt Design, i18n (DE/EN), `api()`-Fehlermeldungen und `watchRev` der übrigen Seiten.

## Technik (Rahmen, im Gespräch festgelegt bzw. aus dem Bestand)

- **Logik im Controller** (einziger sinnvoller Weg): nur so können HA und mehrere Geräte
  dieselben Tasten auslösen und Halte-Tasten zuverlässig zurückfallen. Ein reines Browser-Modell
  (Seite ruft vorhandene APIs auf) scheidet aus: keine HA-Knöpfe, Halte-Tasten hängen, wenn das
  Handy einschläft.
- Daten: bis 16 Einträge `{name, color, hold, action, param, room}` (`room`: −1 = nicht ändern,
  0 = aus, 1–100). Preset-Bezug **per Name**.
- Speichern: eigener Teil im bestehenden Config-Speicher (NVS, CRC/Serial-Logik aus Paket 2),
  in Backup/Restore enthalten.
- Neue Routen (alle mit `X-DMX`, Adress- und Login-Middleware wie die übrigen):
  - `GET /api/pads` → Belegung + abgeleiteter Aktiv-Zustand + Raumlicht/MQTT-Status + `rev`
  - `POST /api/savePads` (JSON, mit `rev` gegen gleichzeitiges Bearbeiten → 409)
  - `GET /api/pad?n=1..16&a=press|down|keep|up` (press = Einrast-Taste; down/keep/up = Halten)
- Ablauf der Halte-Zeit (600 ms) im Effekt-Task bzw. `loop()`, Zugriff auf `state` unter `StateLock`.
- Neue Seite `data/pads.html` (+ Eintrag in `app.js`-Navigation, Route `/pads` in `web.cpp`).
- Live-Zustand für die Leucht-Anzeige: Seite fragt `GET /api/pads` (bzw. kompakter Status) alle ~1 s
  ab, solange sichtbar – oder nutzt die WebSocket-Statusmeldung, falls dort schon alles enthalten ist
  (Builder entscheidet, Hauptsache auf mehreren Geräten aktuell).

## Dem Builder überlassen

- Genaue Struktur der Speicherung (eigener Blob vs. Teil des Config-JSON), solange Backup sie enthält.
- Ob Effekt-Tasten nur bei „kein Preset aktiv“ leuchten oder einfach beim gleichen Effektnamen.
- Layout-Feinheiten des Bearbeiten-Dialogs, Farbwähler (nativ `<input type=color>` reicht).
- Ob die feste Master-Leiste der Live-Seite auch auf der Tasten-Seite erscheint.
