# Handbuch – ESP32 DMX Audio-Reactive Controller

**Deutsch** | [English](Manual.en.md)

Dieses Handbuch erklärt die Bedienung über die Web‑Oberfläche – Seite für Seite, vom ersten Start
bis zur Anbindung an Home Assistant. Aufbau, Pinbelegung ab Werk und Installation der Firmware stehen
in der [README](../../Readme.md); die Pins lassen sich unter *System → Anschlüsse (Pins)* ändern
(→ [9.8](#98-anschlüsse-pins)).

## Inhalt

1. [Erste Schritte](#1-erste-schritte)
2. [Die Oberfläche](#2-die-oberfläche)
3. [Live – die Hauptseite](#3-live--die-hauptseite)
4. [Tasten – Stimmungen auf Knopfdruck](#4-tasten--stimmungen-auf-knopfdruck)
5. [Lampen & DMX](#5-lampen--dmx)
6. [Lauflicht‑Editor](#6-lauflicht-editor)
7. [Moving Head](#7-moving-head)
8. [DMX‑Monitor](#8-dmx-monitor)
9. [System](#9-system)
10. [Update & Backup](#10-update--backup)
11. [Taster und Fußschalter](#11-taster-und-fußschalter)
12. [Probleme und Lösungen](#12-probleme-und-lösungen)

---

## 1. Erste Schritte

1. **Einschalten.** Beim ersten Start (oder wenn das eigene WLAN nicht erreichbar ist) öffnet der
   Controller einen eigenen Hotspot **`DMX-Controller`**, Passwort **`12345678`**.
2. **Verbinden.** Handy oder Laptop mit dem Hotspot verbinden und **http://192.168.4.1** öffnen.
3. **WLAN einrichten.** Menü **System → WLAN**: Netzwerke scannen, eigenes WLAN wählen, Passwort
   eintragen, **Verbinden & neu starten**. Danach ist der Controller unter
   **http://dmx-controller.local** erreichbar oder unter der IP, die das Display bzw. die Fritz!Box anzeigt.
4. **Lampen anlegen.** Menü **Lampen**: Typ wählen, Startadresse und Anzahl eintragen,
   **+ Hinzufügen**, dann **Speichern**. Mit **Test** prüfen, ob die richtige Lampe reagiert
   (→ [Kapitel 5](#5-lampen--dmx)).
5. **Mikrofon einmessen.** Unter **System → Mikrofon & Standby → Mikrofon einmessen …**
   (→ [Kapitel 9.7](#97-mikrofon-standby-gerät-version-wartung)). Danach reagiert das Licht sauber auf die Musik im Raum.
6. **Passwörter ändern.** Unter **System → Zugang & Passwörter** das Update‑ und das Hotspot‑Passwort
   ändern – die Werkseinstellungen stehen öffentlich im Quellcode.

> Die Oberfläche gibt es auf **Deutsch und Englisch**: Umschalter **DE | EN** oben rechts.
> Jeder Browser merkt sich seine Sprache.

---

## 2. Die Oberfläche

Die Oberfläche läuft in jedem Browser – Handy, Tablet oder PC – und braucht keine App. Mehrere Geräte
können gleichzeitig bedienen; Änderungen erscheinen auf allen anderen automatisch.

| Breiter Bildschirm | Handy |
|---|---|
| ![Live-Seite am PC](img/de/live.png) | ![Menü am Handy](img/de/menu-phone.png) |

- **Menü:** Am PC stehen alle Seiten oben in der Leiste. Am Handy steht dort nur die aktuelle Seite,
  **☰** klappt die übrigen als Raster auf.
- **Moving Head** erscheint im Menü nur, wenn ein Moving Head angelegt ist.
- **Meldungen** (gespeichert, Fehler, keine Verbindung) erscheinen kurz am unteren Rand.
- **Hinweis‑Leisten** oben auf der Live‑Seite melden besondere Zustände, z. B. „Master steht nur auf 3 %“
  (mit Knopf **Master auf 100 %**), Standby, PC‑Steuerung aktiv, Licht laut Zeitplan aus
  (mit **Jetzt einschalten**) oder ein Speicherfehler.

---

## 3. Live – die Hauptseite

Die Live‑Seite ist für den Abend gedacht: oben die wichtigsten Bedienelemente, darunter
aufklappbare Bereiche für die Feinheiten. Was auf‑ oder zugeklappt ist, merkt sich der Browser.

![Live-Seite mit allen Bereichen aufgeklappt](img/de/live-settings.png)

### 3.1 Master-Leiste (unten, immer sichtbar)

| Element | Wirkung |
|---|---|
| **Master** | Gesamthelligkeit aller Lampen (0–255). Daneben steht der laufende Effekt. |
| **STROBE** | Weißes Stroboskop, **solange gedrückt** gehalten wird. |
| **BLACKOUT** | Alle Lampen dunkel / wieder an (Umschalter). |
| **NEBEL** | Nebelmaschine, solange gedrückt – nur sichtbar, wenn eine eingerichtet ist (→ [5.4](#54-nebelmaschine)). |

Am Handy liegt die Leiste fest am unteren Rand, damit sie beim Scrollen immer erreichbar ist.

![Live-Seite am Handy](img/de/live-phone.png)

### 3.2 Live Audio Status

Zeigt Pegel, Spektrum (16 Bänder), **Beat**, **Drop** und das erkannte Tempo (**BPM**).

- **TAP:** mehrmals im Takt tippen – das Tempo wird übernommen und festgehalten.
- **BPM fest:** hält das aktuelle Tempo fest; ein interner Takt ersetzt dann die Erkennung aus der
  Musik (praktisch bei Musik ohne klaren Bass).

### 3.3 Effekt-Bibliothek

25 eingebaute Effekte, geordnet nach **Farbe & Stimmung**, **Lauflicht**, **Musik** und
**Strobe & Weiß**, dazu **eigene Lauflichter** aus dem [Lauflicht‑Editor](#6-lauflicht-editor).
Ein Tipp schaltet um (mit weichem Übergang). **Lange drücken** (am PC: Maus darüber halten) zeigt,
was der Effekt macht.

Die Musik‑Effekte (**Disco**, **Disco2**, **Light Organ**, **Pump**, **Snare Flash**, **Bass Wave**)
reagieren direkt auf Kick, Snare und Bass. Der Takt läuft auch in Breakdowns (ohne Kick) im gemerkten
Tempo weiter; **Pump** pulsiert dort schwächer und beim Drop wieder voll. Erst nach etwa 4 s Stille
(oder 30 s ohne Kick) hält der Takt an (BPM 0). Ohne festen Rhythmus (z. B. Wiener Walzer ohne
Schlagzeug, Balladen) hält er nach etwa 10–15 s ebenfalls an, statt mit falschem Tempo weiterzulaufen;
für solche Lieder das Tempo per **TAP** vorgeben.

### 3.4 Presets

Ein Preset speichert **Effekt, Farbe, Tempo, Master, Gruppen und Palette** unter einem Namen
(bis zu 16 Presets). Antippen ruft es auf; unter dem Namen steht, was es enthält
(z. B. „Disco2 · 44 %“).

- **Speichern:** Namen eintragen und **Speichern** – der aktuelle Zustand wird zum Preset.
  Ein vorhandener Name wird überschrieben.
- **Bearbeiten** blendet zusätzlich ein:
  - **⚡ Energie** für die Auto‑Show nach Musik: Tippen wechselt aus → ruhig → mittel → wild.
  - **✕** löscht das Preset.

### 3.5 Grundfarbe, Tempo & Übergang

- **Grundfarbe:** Farbkreis oder einer der sechs Farbpunkte. Wählen einer Farbe schaltet auf den
  Effekt *Static*.
- **Effekt Speed:** Tempo der Effekte in Millisekunden pro Schritt.
- **Im Takt:** Effekte laufen stattdessen mit der Musik – ½, 1 oder 2 Beats pro Schritt.
- **Übergang:** wie weich zwischen Effekten, Farben und Presets überblendet wird (0 = sofort).
- **Breite:** wie viele Lampen bei Chase/Bounce gleichzeitig leuchten.
- **Intensität:** je nach Effekt Flackern, Dichte, Wellenabstand, Blitzlänge oder Nachleuchten.

### 3.6 Audio & Drop

- Mikrofon‑Schwelle und Einmessen stehen auf der Seite *System* (→ [9.7](#97-mikrofon-standby-gerät-version-wartung)).
- **Helligkeit folgt Lautstärke:** Lampen werden bei leiser Musik dunkler (leicht bis voll).
- **Drop‑Erkennung:** erkennt den „Drop“: Nach einem Groove (mindestens 8 Kicks am Stück) kommt
  1,5–30 s kein Kick, dann setzt der Kick kräftig wieder ein. Ein plötzlicher Energiesprung im Groove
  zählt ebenfalls. Auch Stopptakte und Fills in Schlager, Pop oder Rock können einen Drop auslösen –
  schalte die Erkennung bei solcher Musik einfach aus. **Bei Drop:** Strobe, weißer Blitz,
  Farbexplosion oder ein bestimmtes Preset. **Nebelstoß bei Drop** startet zusätzlich die Nebelmaschine.

### 3.7 Farbpalette und Gruppen

- **Farbpalette:** 2–8 eigene Farben, die Chase, Disco, Fade & Co. statt der Standardfarben verwenden.
- **Gruppen:** Lampen werden auf der Seite *Lampen* einer von bis zu 4 Gruppen zugeordnet. Jede Gruppe
  kann einen eigenen Effekt und eine eigene Farbe bekommen; ohne eigenen Effekt folgt sie dem Haupteffekt.

### 3.8 Auto-Show

- **Auto‑Show:** schaltet die Presets alle 16/32/64/128 Beats weiter.
  **nach Musik‑Energie** wählt stattdessen ein Preset, das zur Musik passt (ruhig/mittel/wild,
  siehe ⚡ bei den Presets) und wechselt sofort bei einem Drop.
- Den **Standby** ohne Musik stellst du auf der Seite *System* ein (→ [9.7](#97-mikrofon-standby-gerät-version-wartung)).

### 3.9 Cue-Liste

Feste Abläufe: Jeder Cue ruft ein Preset auf und läuft eine bestimmte Zeit (in Beats oder Sekunden).
**+ Cue**, **Liste speichern**, **Endlos wiederholen**, **▶ Start**, **⏭ Nächster**, **■ Stopp**.
Start beendet die Auto‑Show.

---

## 4. Tasten – Stimmungen auf Knopfdruck

Die Seite **Tasten** ist für den Abend am Handy gedacht: 16 große, frei belegbare Tasten. Eine Taste
kann eine **Licht‑Aktion** auslösen und zusätzlich die **Raumbeleuchtung** über Home Assistant
dimmen – z. B. „Party“: Preset starten und Deckenlicht auf 20 %.

| Bedienen | Bearbeiten |
|---|---|
| ![Tasten-Seite](img/de/pads.png) | ![Taste bearbeiten](img/de/pads-edit.png) |

### 4.1 Bedienen

- **Einrast‑Tasten** (normal): Antippen löst die Taste aus. Die aktive Taste **leuchtet in ihrer
  Farbe** – auf allen Geräten, auch wenn auf der Live‑Seite oder in Home Assistant umgeschaltet wurde.
- **Halte‑Tasten** (Symbol **●** unter dem Namen): wirken nur, **solange der Finger drauf ist**. Beim
  Loslassen kehrt alles zum Zustand davor zurück. Schläft das Handy beim Halten ein oder reißt das
  WLAN ab, lässt der Controller nach spätestens 0,6 s von selbst los.
- Unter dem Namen steht der Raumlicht‑Wert der Taste („20 %“, „Aus“). Ein **⚠** zeigt eine
  Preset‑Taste, deren Preset es nicht mehr gibt – sie schaltet dann nur noch das Raumlicht.
- Die Fußzeile zeigt den zuletzt gesendeten Raumlicht‑Wert und ob **MQTT verbunden** ist.
- Unten liegt fest dieselbe **Master‑Leiste** wie auf der Live‑Seite: **Master**, **STROBE**
  (solange gedrückt) und **BLACKOUT** (→ [3.1](#31-master-leiste-unten-immer-sichtbar)).

### 4.2 Was eine Taste tun kann

| Licht‑Aktion | Einrasten | Halten |
|---|---|---|
| **Preset** | Preset aufrufen | Preset, solange gehalten |
| **Effekt** | Effekt setzen | Effekt, solange gehalten |
| **Farbe** | Farbe setzen (Effekt *Static*) | Farbe, solange gehalten |
| **Strobe** | – | Strobe, solange gehalten |
| **Blackout** | an/aus | dunkel, solange gehalten |
| **Blitz (weiß)** | – | alle Lampen voll weiß (unabhängig vom Master), solange gehalten |
| **Cue‑Liste** | Start/Stopp | – |
| **Auto‑Show an/aus** | an/aus | – |

- **Preset‑, Effekt‑ und Farb‑Tasten** verhalten sich wie Radioknöpfe: erneutes Antippen ändert
  nichts. **Blackout, Cue‑Liste und Auto‑Show** schalten beim zweiten Tippen wieder aus. Eine
  Preset‑, Effekt‑ oder Farb‑Taste beendet auch einen Blackout, damit die Stimmung zu sehen ist.
- Eine eingerastete Licht‑Aktion **beendet eine laufende Cue‑Liste und schaltet die Auto‑Show aus**,
  damit die gewählte Stimmung nicht nach ein paar Sekunden überschrieben wird. Zurück geht es mit der
  Taste *Auto‑Show an/aus* oder auf der Live‑Seite.
- Während eine **Halte‑Taste** gedrückt ist, pausieren Auto‑Show, Cue‑Liste und Drop‑Preset; danach
  laufen sie weiter. Was gehalten wird, wird nie dauerhaft gespeichert.
- Ist eine Taste aktiv, zeigt die **Live‑Seite** einen Hinweis „Taste „…“ ist aktiv.“ mit
  **Ausrasten**: Das Raumlicht geht zurück auf den Wert davor, Blackout, Cue‑Liste und Auto‑Show
  einer Taste gehen aus, eine gehaltene Taste wird losgelassen. Preset, Effekt oder Farbe bleiben
  stehen – die Taste leuchtet aber nicht mehr, bis sie wieder gedrückt wird.
- Wird das Licht gerade **von außen gesteuert** (Sync‑Slave oder PC‑Steuerung per Art‑Net/sACN),
  schalten Tasten nur das Raumlicht; die Seite zeigt einen Hinweis.
- Ein Tastendruck zählt als Bedienung: Er weckt aus dem Standby.

### 4.3 Tasten belegen

1. **Bearbeiten** antippen – freie Tasten zeigen ein **+**.
2. Taste antippen. Darunter erscheinen die Einstellungen:
   - **Name** (bis 16 Zeichen, Emoji erlaubt) und **Farbe** der Taste,
   - **Licht‑Aktion** mit Preset‑, Effekt‑ oder Farbauswahl,
   - **Verhalten**: Einrasten oder Halten (bei Strobe/Blitz und Cue/Auto‑Show fest vorgegeben),
   - **Raumlicht**: *nicht ändern*, *Aus* oder *dimmen auf …* 1–100 %.
   - **Master**: *nicht ändern* oder *setzen auf …* 0–255. Gilt nach der Licht‑Aktion, also auch
     gegen den Master eines Presets. Eine Halte‑Taste stellt ihn nur um, solange sie gedrückt ist.
     Auf der Taste steht dann z. B. „M 180“.
   - **Drop‑Erkennung**: *nicht ändern*, *an* oder *aus* – z. B. Schlager‑Taste ohne Drops,
     EDM‑Taste mit Drops. Eine Halte‑Taste stellt sie nur um, solange sie gedrückt ist.
3. **Übernehmen** speichert sofort im Controller; alle Geräte sehen die neue Belegung.
   **Taste leeren** macht die Taste wieder frei.
4. **Fertig** beendet das Bearbeiten.

Eine Taste nur mit Raumlicht, Master oder Drop‑Wahl (ohne Licht‑Aktion) ist erlaubt.

Die Belegung steht im Einstellungsspeicher des Controllers und bleibt bei Updates über WLAN,
GitHub oder USB (Firmware/Weboberfläche) erhalten. Nur das Komplett‑Image `…-komplett.bin` ab
Adresse 0x0 löscht alle Einstellungen (für neue Controller) – vorher ein Backup laden. Wurde dieselbe Taste inzwischen auf
einem anderen Gerät geändert, fragt die Seite vor dem Überschreiben nach.

### 4.4 Raumlicht über Home Assistant

Der Controller dimmt die Raumlampen nicht selbst, sondern meldet den Wert per **MQTT** an Home
Assistant (Topic `<MQTT‑Topic>/room`, z. B. `dmxcontroller/room`, Inhalt `{"brightness": 20}`,
0 = aus). Eine Automation in Home Assistant setzt das um:

1. MQTT im Controller einrichten (→ [9.6](#96-mqtt--home-assistant)).
2. Auf der Tasten‑Seite **Raumlicht in Home Assistant einrichten** aufklappen – dort steht die fertige
   Automation mit dem richtigen Topic.
3. In Home Assistant: *Einstellungen → Automationen → Neue Automation → ⋮ → In YAML bearbeiten*,
   einfügen, `light.wohnzimmer` durch die eigenen Lampen ersetzen, speichern.

**Zurück zum Zustand von vorher:** Beim ersten Dimmen merkt sich Home Assistant den Zustand der
Lampen. Tippst du die leuchtende Taste **erneut an** (oder lässt eine Halte‑Taste los), gehen die
Lampen genau in diesen Zustand zurück; die Fußzeile zeigt dann „wiederhergestellt“. Wer die
Automation schon vor dieser Funktion eingerichtet hat, fügt sie einmal neu ein.

Die Nachricht wird nicht gespeichert („nicht retained“): Startet Home Assistant neu, wiederholt es
keine alten Befehle. Mehr dazu: [Raumlicht über Home Assistant](../home-assistant-raumlicht.md).

Außerdem erscheint jede belegte **Einrast‑Taste als Knopf** in Home Assistant (Gerät
„DMX Controller“), und der Sensor **„Aktive Taste“** zeigt, welche Taste gerade leuchtet – so lassen
sich Tasten auch aus Automationen oder per Sprachbefehl auslösen.

---

## 5. Lampen & DMX

Hier steht, welche Lampen an welcher DMX‑Adresse hängen und wie ihre Kanäle belegt sind.
Änderungen an Lampen und Typen gelten erst nach **Speichern** (Leiste unten; **Verwerfen** macht
sie rückgängig).

![Lampen & DMX](img/de/lamps.png)

### 5.1 Lampen

- **Lampen hinzufügen:** Name, Typ, Startadresse und Anzahl. Mehrere Lampen werden durchnummeriert
  (PAR 1, PAR 2 …) und bekommen lückenlos aufeinanderfolgende Adressen.
- In der Liste lassen sich Name, Typ, Startadresse und **Gruppe** ändern.
- **▲ ▼** ändern die Reihenfolge – sie ist auch die Reihenfolge für Lauflichter.
- **Finden** lässt die Lampe weiß blinken, **Test** zeigt nacheinander Rot, Grün, Blau, Weiß und alles an.
- **Kopie** legt eine gleiche Lampe direkt dahinter an (auf der nächsten freien Adresse), **✕** löscht sie.
- **Adressen neu durchnummerieren** schließt Lücken in der Adressvergabe.

### 5.2 Adressbelegung

Die Karte zeigt alle 512 DMX‑Kanäle (eine Zeile = 32 Kanäle), farbig je Lampe. Überschneidungen sind
rot markiert. Antippen eines Kanals springt zur Lampe in der Liste. Normalerweise werden nur die
belegten Zeilen gezeigt – **Alle 512 Kanäle anzeigen** zeigt den ganzen Bereich.

### 5.3 Lampentypen

Ein Lampentyp beschreibt ein Gerätemodell: auf welchem Kanal Dimmer, Rot, Grün, Blau, Weiß,
Pan/Tilt, Gobo usw. liegen – so wie in der Anleitung der Lampe (1 = erster Kanal). Kanäle ohne
Funktion (z. B. Strobe oder Modus der Lampe) sendet der Controller mit 0.

Für typische Geräte gibt es 22 **Vorlagen**: RGB/RGBW, PARs mit 5–10 Kanälen (auch mit
Amber/UV) sowie Moving Heads (Spot, Mini‑Wash, Wash, Beam). Sie stehen direkt in der Typ‑Auswahl
beim **Hinzufügen** – wer eine wählt, bekommt den Typ automatisch angelegt – und unter
**Neuer Lampentyp** als Ausgangspunkt für eigene Typen. Die Kanal‑Reihenfolge steht im Namen der
Vorlage; vergleiche sie mit der Anleitung der Lampe und passe sie bei Bedarf mit **Bearbeiten** an.
**Bearbeiten** öffnet einen vorhandenen Typ, **✕** löscht ihn (nur wenn keine Lampe ihn nutzt).

### 5.4 Nebelmaschine

DMX‑Kanal (0 = keine), Stärke, Dauer des Stoßes bei einem Drop und automatischer Nebel alle
X Minuten für Y Sekunden. Diese Werte werden **sofort** gespeichert. Der Nebelkanal wirkt unabhängig
von Master und Blackout. Ob bei Drops genebelt wird, stellst du auf der Live‑Seite ein.

---

## 6. Lauflicht-Editor

Eigene Lauflichter malen: **Zeile = Schritt, Spalte = Lampe**. Sie erscheinen danach als Effekte
(★) auf der Live‑Seite und auf der Tasten‑Seite. Der Editor steht nicht im Menü: Er öffnet sich auf der
Live‑Seite in der Effekt‑Bibliothek bei den Lauflichtern mit **✎ Malen …**.

![Lauflicht-Editor](img/de/chase.png)

1. Einen der 4 Plätze wählen, Namen vergeben, Anzahl **Lampen** (bis 8) und **Schritte** (bis 16).
2. Pinselfarbe wählen und in das Raster tippen oder darüberwischen.
3. **weich überblenden** blendet zwischen den Schritten über statt hart zu springen.
4. **Testen** spielt das Muster auf den Lampen ab, **Speichern** übernimmt es.

**Lauflicht‑Muster** füllt das Raster mit einem einfachen Lauflicht in der Pinselfarbe,
**Alles schwarz** leert es. Gibt es mehr Lampen als
Spalten, wiederholt sich das Muster. Das Tempo kommt vom Speed‑Regler bzw. von „Im Takt“.

---

## 7. Moving Head

Nur sichtbar, wenn auf der Seite *Lampen* ein Moving Head angelegt ist.

![Moving Head](img/de/mh.png)

- **Head auswählen** und mit dem **Joystick** ausrichten.
- **PUNKT A (Start)** und **PUNKT B (Ende)** legen den Bewegungsbereich fest.
- **MOTOR‑TEST** lässt den gewählten Head zur Probe im Takt (120 BPM) fahren, bis erneut gedrückt wird.
- **BPM AUTO** bewegt die Heads im Takt der Musik. Muster: Kreis, liegende Acht, Schwenk, Nicken
  oder zufällige Positionen – **Heads versetzt** ergibt eine Welle statt gleichlaufender Bewegung.
- **Positionen:** aktuelle Stellung aller Heads unter einem Namen speichern (bis zu 8) und später
  anfahren (schaltet BPM Auto für diese Heads aus).
- Eckpunkte, Positionen und Zusatzkanäle gehören zur Lampe, nicht zu ihrem Namen: Umbenennen oder
  Verschieben auf der Lampen‑Seite behält sie. Steht bei einer Position **⚠**, stammt sie von einer
  älteren Firmware, und mehrere Lampen hatten denselben Namen – dann die Heads ausrichten und die
  Position neu speichern.
- **Zusatzkanäle** des gewählten Heads: Gobo, Farbrad, Prisma, Fokus.

---

## 8. DMX-Monitor

Zeigt live, was der Controller auf jedem Kanal sendet (farbig nach Funktion), und die Auslastung
der beiden Prozessorkerne. **Pause** hält die Anzeige an.

![DMX-Monitor](img/de/monitor.png)

**Kanaltest:** einzelne DMX‑Kanäle von Hand setzen – gut, um eine neue Lampe auszuprobieren, bevor
ihr Typ angelegt ist. Die Werte haben Vorrang vor den Effekten und enden 2 Minuten nach der letzten
Änderung oder mit **Alle zurücksetzen**.

---

## 9. System

Netzwerk, Zugang, Zeitplan, Anbindung an andere Geräte und Wartung.

![System](img/de/system.png)

### 9.1 WLAN

Netzwerke scannen, SSID und Passwort eintragen, **Verbinden & neu starten**. Klappt die Verbindung
nicht, öffnet der Controller nach einer Minute wieder seinen Hotspot. Zum Ändern oder Löschen des
WLANs fragt der Browser nach dem Update‑Login (über den Hotspot geht es ohne).

### 9.2 Zugang & Passwörter

- **Bedienung nur mit Passwort:** schützt alle Seiten. Der Browser fragt einmal nach Benutzer und
  Passwort; Update und Backup nutzen dann dieses Passwort.
- **Update‑ und Hotspot‑Passwort:** ab Werk `admin` / `dmxupdate` und `12345678` – bitte ändern.
  Das Update‑Passwort gilt auch für den Upload aus PlatformIO.
- **Passwort vergessen?** Beim Einschalten einen **Tap‑Taster** (ab Werk GPIO 14) gedrückt halten:
  Der Passwortschutz ist aus, Update‑ und Hotspot‑Passwort sind wieder ab Werk
  (→ [Notausgang](#notausgang-passwort-vergessen)).

### 9.3 Zeitplan

Licht nur zu bestimmten Zeiten (**an ab** / **aus ab**, auch über Mitternacht), optional mit einem
Preset beim Einschalten. Die Uhrzeit kommt aus dem Internet; ohne Uhrzeit bleibt das Licht an.
Außerhalb der Zeit ist alles dunkel – auf der Live‑Seite lässt sich das mit **Jetzt einschalten**
bis zum nächsten Wechsel überstimmen.

### 9.4 PC-Steuerung (Art-Net / sACN)

Erlaubt die Steuerung durch Lichtsoftware wie QLC+. In der Software einen Art‑Net‑ oder
E1.31‑Ausgang auf die IP des Controllers und das gleiche **Universum** einstellen
(Universum 1 = Art‑Net‑Universum 0 bzw. sACN‑Universum 1). Solange Daten kommen, steuert der PC die
Lampen (nur Blackout und Strobe wirken noch); 3 s nach dem letzten Paket übernehmen wieder die Effekte.

### 9.5 Mehrere Controller synchron

Ein Controller ist **Master**, die anderen **Slave** – gleiche **Gruppe**, gleiches WLAN. Der Master
sendet per ESP‑NOW Beat, Tempo, Effekt, Farben, Palette, Blackout, Strobe und Drops; die Slaves
übernehmen das für ihre eigenen Lampen. Fällt der Master aus, arbeitet ein Slave nach 1,5 s wieder
selbstständig.

### 9.6 MQTT / Home Assistant

**MQTT verwenden**, Broker (IP oder Name), Port, Benutzer, Passwort und Topic eintragen,
**MQTT speichern**. Der Status zeigt, ob die Verbindung steht. Voraussetzung ist ein MQTT‑Broker,
z. B. das Mosquitto‑Add‑on in Home Assistant.

Home Assistant findet den Controller automatisch und legt an:

| In Home Assistant | Bedeutung |
|---|---|
| **Licht** | an/aus = Blackout, Helligkeit = Master, Farbe, Effekte |
| **Preset** (Auswahl) | Preset aufrufen / aktuelles Preset |
| **BPM** (Sensor) | erkanntes Tempo |
| **Knöpfe** je belegter Einrast‑Taste | Taste auslösen (→ [4.4](#44-raumlicht-über-home-assistant)) |
| **Aktive Taste** (Sensor) | Name der leuchtenden Taste |

### 9.7 Mikrofon, Standby, Gerät, Version, Wartung

- **Mikrofon einmessen …** – einmal pro Raum empfohlen:
  1. Musik aus, Raum ruhig: **Stille messen (3 s)**
  2. Musik so laut wie auf der Party: **Musik messen (8 s)**
  3. **Übernehmen**
- **Audio Noise Gate:** Empfindlichkeit in % der eingemessenen Schwelle (100 = eingemessen,
  höher = reagiert nur auf Lauteres).
- **Standby nach … ohne Musik:** Läuft so lange keine Musik, wechselt der Controller in eine ruhige
  Szene (gewähltes Preset oder nur gedimmt). Kommt Musik zurück, geht es dort weiter, wo es war.
  Wer in der Zwischenzeit selbst etwas einstellt, behält seine Einstellung.
- **Display ausschalten nach …:** schützt das OLED vor dem Einbrennen; nach der halben Zeit wird es
  gedimmt. Musik, Bedienung oder ein Taster wecken es wieder.
- **Version:** installierte Firmware und Oberfläche, **Nach Updates suchen**.
- **Gespeichertes WLAN löschen:** der Controller startet danach mit seinem Hotspot.

### 9.8 Anschlüsse (Pins)

Hier stellst du ein, an welchen GPIOs Mikrofon, DMX‑Modul, Display und Taster hängen – nützlich für
ein anderes ESP32‑Board oder eine eigene Platine. Ab Werk gilt die Belegung aus der
[README](../../Readme.md#pinbelegung).

![Anschlüsse (Pins)](img/de/system-pins.png)

- **Mikrofon (I2S):** WS, SCK und SD des Mikrofons.
- **DMX:** **TX** an den Eingang DI des RS485‑Moduls, **Enable** an DE/RE. Ein MAX485 braucht Enable
  immer; „keiner“ nur für Module, die die Senderichtung selbst umschalten.
- **Display vorhanden:** aus, wenn kein OLED angeschlossen ist – dann sind SDA und SCL frei, z. B. für Taster.
- **Taster:** bis zu 8, je Pin und Funktion (→ [Kapitel 11](#11-taster-und-fußschalter)).

Angeboten werden nur Pins, die beim ESP32 gefahrlos nutzbar sind (4, 5, 13, 14, 16–19, 21–23, 25–27,
32, 33; mit PSRAM ohne 16/17). GPIO 34–39 können nur Eingang sein: Sie stehen nur für Mikrofon‑SD und
Taster zur Wahl und brauchen dort einen Pull‑up‑Widerstand. Ist ein Pin doppelt belegt, wird er rot
markiert und **Pins speichern** ist gesperrt.

**Pins speichern** startet den Controller neu (das Licht ist kurz aus); es fragt nach dem Update‑Login,
über den Hotspot geht es ohne. **Pins auf Werkseinstellung** stellt die Belegung ab Werk wieder her.
Ein Backup enthält die Pins, beim Wiederherstellen behält das Gerät aber seine eigenen – ein Backup
von einem anders verdrahteten Controller schadet also nicht.

---

## 10. Update & Backup

Die Seite **Update** (unter *System → Wartung* mit **Update & Backup**) fragt nach dem Update‑Login (ab Werk `admin` / `dmxupdate`, bei eingeschaltetem
Passwortschutz dessen Zugangsdaten).

![Update & Backup](img/de/update.png)

- **Update von GitHub:** zeigt die installierte und die neueste Version. **Installieren** startet den
  Controller in einen Update‑Modus: Er lädt Firmware und Oberfläche selbst herunter (Internet nötig)
  und startet neu. Licht und Musik stehen dabei etwa eine Minute still.
- **Firmware‑Datei / Dateisystem hochladen:** `firmware.bin` bzw. `littlefs.bin` aus einem Release
  oder aus PlatformIO. Firmware und Oberfläche immer zusammen aktualisieren.
- **Einstellungen sichern:** **Backup herunterladen** speichert alle Einstellungen (Lampen, Presets,
  Cue‑Liste, Lauflichter, Tasten …) als Datei – ohne WLAN‑Passwort. Vor jedem Update lädt die Seite
  automatisch ein Backup herunter (abschaltbar).
- **Backup wiederherstellen:** spielt eine solche Datei zurück; der Controller startet danach neu.
  WLAN und Passwörter des Geräts bleiben erhalten.

Einstellungen bleiben bei Updates erhalten.

---

## 11. Taster und Fußschalter

Optional lassen sich bis zu 8 Taster oder Fußschalter anschließen, jeweils zwischen GPIO und GND
(keine Widerstände nötig; an GPIO 34–39 einen Pull‑up‑Widerstand, z. B. 10 kΩ nach 3,3 V).
Pin und Funktion stellst du unter *System → Anschlüsse (Pins)* ein (→ [9.8](#98-anschlüsse-pins)).

| Funktion | Wirkung |
|---|---|
| Strobe (halten) | Strobe, solange gedrückt |
| Blackout an/aus | schaltet Blackout um |
| Nebel (halten) | Nebel, solange gedrückt |
| Tap‑Tempo | Tempo eintippen |
| Nächstes / vorheriges Preset | blättert durch die Presets |
| Blitz (halten) | alle Lampen weiß, solange gedrückt |
| Auto‑Show an/aus | schaltet die Auto‑Show um |
| Taste (Tasten‑Seite) | löst Taste 1–16 der [Tasten‑Seite](#4-tasten--stimmungen-auf-knopfdruck) aus; Halte‑Tasten wirken, solange gedrückt |

Ab Werk: 25 Strobe, 26 Blackout, 27 Nebel, 14 Tap‑Tempo, 13 nächstes Preset.

#### Notausgang (Passwort vergessen)

Wer beim Einschalten einen Taster mit Funktion **Tap‑Tempo** gedrückt hält (nicht an GPIO 34–39),
schaltet den Passwortschutz aus und setzt Update‑ und Hotspot‑Passwort auf Werkseinstellung zurück.
Gibt es keinen solchen Taster, gilt GPIO 14 – aber nur, wenn GPIO 14 sonst nicht belegt ist. Die Seite
zeigt, welcher Pin der Notausgang ist, und warnt, wenn es keinen gibt – also am besten immer einen
Tap‑Taster belegen. Ohne Notausgang hilft bei vergessenem Passwort nur, die Firmware per USB neu
aufzuspielen und dabei den Speicher zu löschen (alle Einstellungen gehen verloren; vorher ein Backup
machen). Solange du das Passwort noch weißt bzw. der Passwortschutz aus ist, kommst du jederzeit an
**Pins auf Werkseinstellung** – über den Hotspot auch ohne Update‑Login.

---

## 12. Probleme und Lösungen

| Problem | Lösung |
|---|---|
| **Controller nicht erreichbar** | Nach einer Minute ohne WLAN öffnet er den Hotspot `DMX-Controller` (http://192.168.4.1). `dmx-controller.local` funktioniert nicht auf jedem Gerät – dann die IP verwenden (Display oder Router). |
| **Lampen bleiben dunkel** | Hinweis‑Leisten auf der Live‑Seite prüfen: Blackout, Master zu niedrig, Zeitplan „aus“, PC‑Steuerung aktiv. Im Monitor sehen, ob Werte gesendet werden; mit *Lampen → Test* Adresse und Typ prüfen. |
| **Falsche Farben** | Kanalbelegung des Lampentyps mit der Anleitung der Lampe vergleichen; viele Lampen haben mehrere Kanal‑Modi. |
| **Licht reagiert kaum / zu viel auf Musik** | Mikrofon neu einmessen, Noise Gate anpassen. |
| **Licht wechselt von selbst** | Auto‑Show, Cue‑Liste, Standby, Drop‑Preset oder Zeitplan sind aktiv. |
| **Tasten schalten kein Licht** | Hinweis auf der Tasten‑Seite: Licht wird von außen gesteuert (Sync‑Slave oder Art‑Net/sACN). Fehlt das Preset (⚠), die Taste neu belegen. |
| **Raumlicht reagiert nicht** | Fußzeile der Tasten‑Seite: „MQTT verbunden“? In Home Assistant unter *MQTT → Auf Topic hören* `dmxcontroller/room` beobachten und die Automation prüfen. |
| **Passwort vergessen** | Beim Einschalten einen Tap‑Taster halten (ab Werk GPIO 14, → [Notausgang](#notausgang-passwort-vergessen)). |
| **Nach Pin‑Änderung: kein Ton, kein DMX oder Display dunkel** | Belegung unter *System → Anschlüsse (Pins)* mit der Verdrahtung vergleichen oder **Pins auf Werkseinstellung**. Die Web‑Oberfläche bleibt auch bei falschen Pins erreichbar. |
| **Hinweis „Speichern fehlgeschlagen“** | Der Controller versucht es automatisch erneut. Bleibt der Hinweis, ein Backup herunterladen. Auch ein Neustart oder Stromausfall mitten im Speichern hinterlässt keinen halben Stand: Beim nächsten Start lädt der Controller den letzten vollständigen Stand und speichert ihn fertig. |
