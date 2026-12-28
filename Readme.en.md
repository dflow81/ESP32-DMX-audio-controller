![ESP32 DMX Logo](doc/Logo.png)

[Deutsch](Readme.md) | **English**

[![ESP32 DMX Controller – video](https://img.youtube.com/vi/crHU-leWDkY/maxresdefault.jpg)](https://youtu.be/crHU-leWDkY?si=FmBRcN0zoc1HT1VW)

# 🎛️ ESP32 DMX Audio‑Reactive Controller

An audio‑reactive DMX controller based on an ESP32. It listens through an I2S microphone,
detects beats, tempo and drops, and uses them to drive RGB lamps, PARs, moving heads and a
fog machine. Everything is controlled from a web interface in the browser – on a phone,
tablet or PC, in German or English.

Great for parties, party rooms, small stages and installations.

📘 **[Manual](docs/manual/Manual.en.md)** – how to use it, page by page, with screenshots
([deutsches Handbuch](docs/manual/Handbuch.md)).

---

## 📸 Screenshots

| Live | Pads (phone) |
|---|---|
| ![Live](docs/manual/img/en/live.png) | ![Pads](docs/manual/img/en/pads.png) |
| **Lamps & DMX** | **Live on a phone** |
| ![Lamps & DMX](docs/manual/img/en/lamps.png) | ![Live on a phone](docs/manual/img/en/live-phone.png) |
| **Chase editor** | **DMX monitor** |
| ![Chase editor](docs/manual/img/en/chase.png) | ![DMX monitor](docs/manual/img/en/monitor.png) |

More screenshots and explanations in the [manual](docs/manual/Manual.en.md).

---

## 🚀 Features

### 🎵 Audio
- I2S microphone (e.g. INMP441), 1024‑point FFT
- Detection of **kick, snare and hi‑hat**, BPM from the music
- A **beat clock** keeps running through breakdowns (damped) – from schlager to EDM, also dense
  music and syncopated kicks (phase after [BTrack](https://github.com/adamstark/BTrack)); follows
  a song change within 2–3 s
- **Drop detection**: groove of kicks, breakdown without kick, strong kick; build‑up with rising
  hi‑hats; or a sudden energy jump; can be turned off, e.g. for schlager
- **Tap tempo** and "lock BPM" – an internal clock then replaces the detection
- **Microphone calibration** (silence + music) for clean noise thresholds in any room
- Live **spectrum** (16 bands), level and beat display in the web interface

### 💡 Effects & show
- **25 effects**, including fade, rainbow, chase, bounce, fire, aurora, strobe, disco,
  light organ and the audio effects **pump**, **snare flash** and **bass wave**
- **On beat**: effects run at ½, 1 or 2 beats per step
- **Smooth transitions** (adjustable, also per preset), **width** and **intensity** per effect
- **Color palette** with 2–8 custom colors for chase, disco, fade & co.
- **Groups** (up to 4) with their own effect and color
- **Presets** (up to 16) with effect, color, speed, master, groups and palette
- **Auto show**: cycle presets every N beats – optionally **matching the energy of the music**
- **Cue list** (up to 32 steps) for fixed sequences
- **Drop reaction**: strobe, white flash, color burst or preset – optionally with a fog burst
- **Custom chases** (4 slots, up to 8 lamps × 16 steps) in a graphical editor
- **Strobe**, **blackout** and **fog** as live buttons (fixed bar with master, also on phones)
- **Brightness follows volume**, **standby** without music, **schedule** (time from the internet)

### 🎹 Pads page
- **16 freely assignable pads** (4 × 4) for the phone – name, color, light action and room light value per pad
- Actions: preset, effect, color, strobe, blackout, white flash, cue list, auto show
- **Latch** or **hold** (hold pads return to the previous state on release)
- Dim the **room light via Home Assistant** (MQTT); pads also appear as buttons in Home Assistant
- Assignment stored in the controller – every device sees the same pads, the active one lights up everywhere

### 🔦 Moving heads
- Joystick control, movement range via point A/B
- **BPM automation** with patterns: circle, figure eight, pan, tilt, random – offset (wave) or in sync
- Save and recall **positions** (up to 8)
- Extra channels **gobo, color wheel, prism, focus**

### 🖥️ Operation & setup
- Web interface with a live area and foldable settings, **German / English**
- **DMX monitor** with **channel test** and "find lamp" (lamp flashes)
- **Templates** for typical fixture layouts (RGB, RGBW, PAR, spot, wash)
- Optional **password protection** for the whole interface
- **OLED display** (IP, BPM, effect, status) with burn‑in protection
- **Buttons / footswitch** (up to 8): strobe, blackout, fog, tap, step presets, flash, auto show or a
  pad of the Pads page
- **Pins configurable in the interface** (microphone, DMX, display, buttons) – also for other ESP32 boards

### 🌐 Network & integration
- Wi‑Fi with automatic hotspot and background reconnect
- **Updates directly from GitHub** at the push of a button, also by file upload or from PlatformIO
- **Art‑Net / sACN (E1.31)**: control from PC lighting software such as QLC+
- **MQTT / Home Assistant** with auto discovery (light, preset selector, BPM sensor,
  buttons for the pads, room light signal)
- **Several controllers in sync** via ESP‑NOW (master/slave)
- **Backup & restore** of all settings as a file

---

## 🔌 Hardware

### Components
- ESP32 DevKit (ESP32‑WROOM)
- I2S microphone INMP441 (or ICS‑43434)
- RS485 transceiver MAX485 for the DMX output
- optional: 0.96" OLED 128×64 (SSD1306, I2C)
- optional: buttons / footswitch

Schematic, PCB layout and 3D views are in the [`PCB/`](PCB/) folder.

### Pinout
This is the factory layout. It can be changed under **System → Connections (pins)** without rebuilding
the firmware (the display can be switched off there and buttons assigned freely, see
[manual 9.8](docs/manual/Manual.en.md#98-connections-pins)).

| Function | GPIO |
|---|---|
| I2S WS (LRCL) | 5 |
| I2S SCK (BCLK) | 18 |
| I2S SD (DOUT) | 19 |
| DMX TX → MAX485 DI | 32 |
| DMX enable → MAX485 DE/RE | 33 |
| OLED SDA | 22 |
| OLED SCL | 21 |
| Button strobe (hold) | 25 |
| Button blackout (on/off) | 26 |
| Button fog (hold) | 27 |
| Button tap tempo | 14 |
| Button next preset | 13 |

Connect each button between GPIO and GND (internal pull‑ups, no resistors needed).
The display is powered with 3.3 V.

---

## 🛠️ Installation

1. Open the project in **VS Code with PlatformIO**.
2. Connect the ESP32 via USB and run **Upload**. The file system (web interface) is uploaded
   automatically afterwards.
3. On first start the ESP32 opens the hotspot **`DMX-Controller`** (password `12345678`).
   Connect to it and open `http://192.168.4.1`.
4. Set up your Wi‑Fi on the **System** page. After that the controller is reachable at
   **`http://dmx-controller.local`** or the IP shown on the display.
5. Add your lamps under **Lamps** (start address, type, optional group) and check them with **Test**.
6. On the **System** page, **calibrate the microphone** under **Microphone & standby**.

Everything else about operation is in the [manual](docs/manual/Manual.en.md).

**Without PlatformIO:** [Releases](../../releases) contain `dmx-controller-<version>-komplett.bin`.
Flash it at address `0x0` with the [ESP Web Flasher](https://espressif.github.io/esptool-js/) (Chrome/Edge)
or with `esptool.py --chip esp32 write_flash 0x0 dmx-controller-<version>-komplett.bin`.
Then continue with step 3.

### Updates
- **From GitHub:** the **Update** page (`/update`, login `admin` / `dmxupdate`) shows the installed
  version and looks for a new release. **Install** restarts the controller into an update mode:
  it downloads firmware and web UI from GitHub itself (needs internet) and then restarts. Light
  and music stop for about a minute. The version number is also shown on the **System** page.
- **File upload:** on the same page, `firmware.bin` or `littlefs.bin` (from
  `.pio/build/esp32dev/` or a release).
- **PlatformIO over Wi‑Fi:** select the `esp32dev_ota` environment and run **Upload**.
- Settings are stored in NVS and survive updates. The update page automatically downloads a
  backup first.
- **Always update firmware and file system together** (PlatformIO does this automatically).
- **Partition table:** the project uses its own partition table (`partitions.csv`, bigger app
  slots). Every controller since v1.0 has it, Wi‑Fi updates work normally. A controller that still
  has the old default table needs **USB once**: today's firmware no longer fits into its app slot
  (PlatformIO stops with a note). `komplett.bin` via USB at address 0x0 also erases settings and
  pads – download a backup on the update page first.

> **Security:** The update login (`dmxupdate`) and hotspot password (`12345678`) are only
> factory defaults and are public in the source code. Set your own on the **System** page under
> **Access & passwords**. For Wi-Fi uploads from PlatformIO, put the new update password
> into a file `platformio_local.ini` (not committed to the repo):
> ```ini
> [env:esp32dev_ota]
> upload_flags = --auth=YOUR_PASSWORD
> ```
> Password protection for operation can also be enabled there.
> Foreign web pages cannot control the controller: API calls need the header `X-DMX`, which only
> its own pages send (your own scripts e.g. with `curl -H "X-DMX: 1" …`).
> **Forgot the password?** Hold a tap button (factory setting GPIO 14) while powering on – this turns password
> protection off and resets the update and hotspot passwords to the factory defaults.

---

## 📖 Operation at a glance

| Page | Contents |
|---|---|
| **Live** | Live status, effects, presets, master bar with strobe/blackout/fog; foldable: color, tempo, audio & drop, palette, groups, automation, cue list |
| **Pads** | 16 freely assignable pads with light action and room light; master bar with strobe/blackout |
| **Lamps** | Lamps and lamp types, templates, address map, fog machine |
| **Moving Head** | Joystick, point A/B, BPM automation, movement patterns, positions, gobo & co. (only with a moving head) |
| **Chases** | Editor for custom chases |
| **Monitor** | Sent DMX values live, channel test, load of both cores |
| **System** | Wi‑Fi, passwords, schedule, Art‑Net/sACN, synchronization, MQTT / Home Assistant, display, buttons, version |
| **Update** | Update from GitHub, upload firmware/file system, backup & restore |

In detail: [manual](docs/manual/Manual.en.md).

### Art‑Net / sACN
Enable it on the **System** page and choose the universe. Universe 1 corresponds to
Art‑Net universe 0 or sACN universe 1 (as shown in QLC+). While data arrives, the PC controls
the lamps; 3 s after the last packet the effects take over again.

### MQTT / Home Assistant
Enter your broker on the **System** page. Home Assistant finds the controller automatically as a
light (on/off = blackout, brightness = master, color, effects), a preset selector and a BPM sensor,
plus one button per assigned latched pad and the sensor "Aktive Taste" (active pad). Pads with a room
light value send `{"brightness": N}` to `<topic>/room` – the matching automation is in
[docs/home-assistant-raumlicht.md](docs/home-assistant-raumlicht.md) and on the Pads page.

### Several controllers
On the **System** page set one controller as **master** and the others as **slave**
(same group, same Wi‑Fi). The slaves follow beat, effect, colors and drops.

---

## 🧩 Project structure

| File | Purpose |
|---|---|
| `src/main.cpp` | Startup, effect task, auto show, cue list, standby, fog |
| `src/audio.cpp` | Microphone, FFT, calibration, spectrum |
| `src/beat.cpp`, `src/fft_mag.cpp` | Kick, tempo, beat clock, drops (no Arduino, testable on the PC); FFT via esp‑dsp |
| `src/btrack.cpp` | Beat phase after BTrack (Adam Stark, Queen Mary University of London), ported |
| `src/effects.cpp` | All effects, palette, chases, drop reactions |
| `src/dmx.cpp` | DMX output (own task), transitions, moving head movement |
| `src/state.cpp` | State, saving/loading in NVS, presets, backup |
| `src/pads.cpp` | Pads page: assignment, latch/hold, room light |
| `src/pins.cpp` | Pin layout: factory setting, validation, emergency reset |
| `src/web*.cpp` | Web server, WebSocket and web API |
| `src/netinput.cpp` | Art‑Net / sACN |
| `src/sync.cpp` / `src/mqtt.cpp` | ESP‑NOW synchronization / MQTT & Home Assistant |
| `src/display.cpp`, `buttons.cpp`, `schedule.cpp`, `wifi.cpp`, `ota.cpp` | Display, buttons, schedule, Wi‑Fi, updates |
| `src/github_update.cpp` | Update directly from GitHub (update mode after a restart) |
| `data/` | Web interface (HTML, CSS, JavaScript, translations) |
| `docs/manual/` | Manual (German/English) with screenshots |
| `tools/test_pads.py`, `tools/test_pins.py` | Device tests (run against a real controller) |
| `tools/pins_test.cpp` | Tests of the pin validation on the PC (g++) |
| `tools/beat_test.cpp`, `tools/beat_synth.cpp` | Tests of the beat/drop detection on the PC with generated test signals (g++) |
| `tools/test_beat.py` | Device test: compute time of the audio analysis |

The work is split across both cores: **core 0** handles Wi‑Fi, audio analysis and the display,
**core 1** DMX output, the web server and the effects.

### Libraries
SparkFun DMX, arduinoFFT, ESPAsyncWebServer / AsyncTCP, ArduinoJson, Adafruit SSD1306, PubSubClient;
the beat tracker core is a port of [BTrack](https://github.com/adamstark/BTrack) (GPL‑3.0)

## 📄 License

GNU General Public License v3.0 – see [LICENSE](LICENSE). Contains a port of BTrack
© 2008–2014 Queen Mary University of London (Adam Stark), also GPL‑3.0.
