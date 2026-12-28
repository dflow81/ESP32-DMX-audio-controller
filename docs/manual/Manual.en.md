# Manual – ESP32 DMX Audio-Reactive Controller

[Deutsch](Handbuch.md) | **English**

This manual explains how to use the web interface, page by page, from the first start to the
Home Assistant connection. Hardware, factory pinout and firmware installation are in the
[README](../../Readme.en.md); the pins can be changed under *System → Connections (pins)*
(→ [9.8](#98-connections-pins)).

## Contents

1. [Getting started](#1-getting-started)
2. [The interface](#2-the-interface)
3. [Live – the main page](#3-live--the-main-page)
4. [Pads – moods at the push of a button](#4-pads--moods-at-the-push-of-a-button)
5. [Lamps & DMX](#5-lamps--dmx)
6. [Chase editor](#6-chase-editor)
7. [Moving head](#7-moving-head)
8. [DMX monitor](#8-dmx-monitor)
9. [System](#9-system)
10. [Update & backup](#10-update--backup)
11. [Buttons and footswitches](#11-buttons-and-footswitches)
12. [Troubleshooting](#12-troubleshooting)

---

## 1. Getting started

1. **Power on.** On the first start (or when your own Wi‑Fi cannot be reached) the controller opens
   its own hotspot **`DMX-Controller`**, password **`12345678`**.
2. **Connect.** Join the hotspot with your phone or laptop and open **http://192.168.4.1**.
3. **Set up Wi‑Fi.** Menu **System → Wi‑Fi**: scan networks, choose yours, enter the password,
   **Connect & restart**. Afterwards the controller is reachable at **http://dmx-controller.local**
   or at the IP shown on the display or in your router.
4. **Add lamps.** Menu **Lamps**: choose the type, enter start address and count, **+ Add**,
   then **Save**. Use **Test** to check that the right lamp responds
   (→ [chapter 5](#5-lamps--dmx)).
5. **Calibrate the microphone.** Under **System → Microphone & standby → Calibrate microphone …**
   (→ [chapter 9.7](#97-microphone-standby-device-version-maintenance)). The lights then react cleanly to the music in your room.
6. **Change the passwords.** Under **System → Access & passwords** change the update and hotspot
   passwords – the factory defaults are public in the source code.

> The interface is available in **German and English**: switch **DE | EN** at the top right.
> Each browser remembers its language.

---

## 2. The interface

The interface runs in any browser – phone, tablet or PC – and needs no app. Several devices can be
used at the same time; changes show up on all the others automatically.

| Wide screen | Phone |
|---|---|
| ![Live page on a PC](img/en/live.png) | ![Menu on a phone](img/en/menu-phone.png) |

- **Menu:** on a PC all pages are listed in the top bar. On a phone only the current page is shown;
  **☰** opens the others as a grid.
- **Moving head** only appears in the menu when a moving head has been added.
- **Messages** (saved, errors, no connection) appear briefly at the bottom.
- **Notice bars** at the top of the Live page report special states, e.g. "master is only at 3 %"
  (with a **Master to 100 %** button), standby, PC control active, lights off by schedule
  (with **Turn on now**) or a save error.

---

## 3. Live – the main page

The Live page is made for the evening: the most important controls at the top, collapsible
sections for the details below. The browser remembers which sections are open.

![Live page with all sections open](img/en/live-settings.png)

### 3.1 Master bar (bottom, always visible)

| Control | Effect |
|---|---|
| **Master** | Overall brightness of all lamps (0–255). The running effect is shown next to it. |
| **STROBE** | White strobe **while held**. |
| **BLACKOUT** | All lamps dark / back on (toggle). |
| **FOG** | Fog machine while held – only visible when one is set up (→ [5.4](#54-fog-machine)). |

On a phone the bar is fixed to the bottom so it is always within reach while scrolling.

![Live page on a phone](img/en/live-phone.png)

### 3.2 Live audio status

Shows level, spectrum (16 bands), **Beat**, **Drop** and the detected tempo (**BPM**).

- **TAP:** tap several times on the beat – the tempo is taken over and locked.
- **Lock BPM:** keeps the current tempo; an internal beat clock then replaces detection from the
  music (handy for music without a clear bass).

### 3.3 Effect library

25 built‑in effects, grouped into **Color & mood**, **Chases**, **Music** and **Strobe & white**,
plus **own chases** from the [chase editor](#6-chase-editor). A tap switches (with a smooth
transition). **Long‑press** (on a PC: hover) shows what the effect does.

The music effects (**Disco**, **Disco2**, **Light Organ**, **Pump**, **Snare Flash**, **Bass Wave**)
react directly to kick, snare and bass. The beat keeps running at the remembered tempo through
breakdowns (no kick); **Pump** pulses weaker there and at full strength again on the drop. The beat
only stops (BPM 0) after about 4 s of silence (or 30 s without a kick). Without a steady rhythm
(e.g. a Viennese waltz without drums, ballads) it also stops after about 10–15 s instead of running on
at a wrong tempo; for such songs set the tempo with **TAP**.

### 3.4 Presets

A preset stores **effect, color, tempo, master, groups and palette** under a name (up to 16 presets).
Tap to recall it; below the name you see what it contains (e.g. "Disco2 · 44 %").

- **Save:** enter a name and press **Save** – the current state becomes a preset. An existing name is
  overwritten.
- **Edit** additionally shows:
  - **⚡ energy** for the auto show by music: tap to cycle off → calm → medium → wild.
  - **✕** deletes the preset.

### 3.5 Base color, tempo & transition

- **Base color:** color wheel or one of the six color dots. Choosing a color switches to the
  *Static* effect.
- **Effect speed:** effect tempo in milliseconds per step.
- **On beat:** effects follow the music instead – ½, 1 or 2 beats per step.
- **Transition:** how smoothly effects, colors and presets crossfade (0 = instant).
- **Width:** how many lamps light up at once for chase/bounce.
- **Intensity:** depending on the effect: flicker, density, wave spacing, flash length or afterglow.

### 3.6 Audio & drop

- The microphone threshold and calibration are on the *System* page (→ [9.7](#97-microphone-standby-device-version-maintenance)).
- **Brightness follows volume:** lamps get darker when the music is quiet (light to full).
- **Drop detection:** detects the "drop": after a groove (at least 8 kicks in a row) no kick comes for
  1.5–30 s, then the kick comes back strong. A sudden energy jump during the groove counts as well.
  Stop bars and fills in schlager, pop or rock can trigger a drop too – simply turn the detection off
  for such music. **On drop:** strobe, white flash,
  color explosion or a chosen preset. **Fog burst on drop** also starts the fog machine.

### 3.7 Color palette and groups

- **Color palette:** 2–8 own colors that chase, disco, fade & co. use instead of the default colors.
- **Groups:** lamps are assigned to one of up to 4 groups on the *Lamps* page. Each group can have its
  own effect and color; without its own effect it follows the main effect.

### 3.8 Auto show

- **Auto show:** steps through the presets every 16/32/64/128 beats.
  **by music energy** picks a preset that matches the music instead (calm/medium/wild, see ⚡ on the
  presets) and switches immediately on a drop.
- The **standby** without music is set on the *System* page (→ [9.7](#97-microphone-standby-device-version-maintenance)).

### 3.9 Cue list

Fixed sequences: each cue recalls a preset and runs for a set time (in beats or seconds).
**+ Cue**, **Save list**, **Loop**, **▶ Start**, **⏭ Next**, **■ Stop**. Start ends the auto show.

---

## 4. Pads – moods at the push of a button

The **Pads** page is made for the evening on a phone: 16 large, freely assignable pads. A pad can
trigger a **light action** and also dim the **room lighting** via Home Assistant – e.g. "Party":
start a preset and set the ceiling light to 20 %.

| Playing | Editing |
|---|---|
| ![Pads page](img/en/pads.png) | ![Editing a pad](img/en/pads-edit.png) |

### 4.1 Playing

- **Latched pads** (normal): tap to trigger. The active pad **lights up in its color** – on every
  device, even when something was switched on the Live page or in Home Assistant.
- **Hold pads** (symbol **●** below the name): only act **while your finger is on them**. On release
  everything returns to the state before. If the phone goes to sleep or Wi‑Fi drops while holding,
  the controller lets go by itself after at most 0.6 s.
- Below the name you see the pad's room light value ("20 %", "Off"). A **⚠** marks a preset pad whose
  preset no longer exists – it then only switches the room light.
- The footer shows the last room light value sent and whether **MQTT is connected**.
- Fixed at the bottom is the same **master bar** as on the Live page: **Master**, **STROBE** (while
  pressed) and **BLACKOUT** (→ [3.1](#31-master-bar-bottom-always-visible)).

### 4.2 What a pad can do

| Light action | Latch | Hold |
|---|---|---|
| **Preset** | recall preset | preset while held |
| **Effect** | set effect | effect while held |
| **Color** | set color (effect *Static*) | color while held |
| **Strobe** | – | strobe while held |
| **Blackout** | on/off | dark while held |
| **Flash (white)** | – | all lamps full white (regardless of master) while held |
| **Cue list** | start/stop | – |
| **Auto show on/off** | on/off | – |

- **Preset, effect and color pads** behave like radio buttons: tapping again changes nothing.
  **Blackout, cue list and auto show** switch off on the second tap. A preset, effect or color pad
  also ends a blackout, so the mood can be seen.
- A latched light action **ends a running cue list and turns the auto show off**, so the chosen mood
  is not replaced after a few seconds. Turn it back on with an *Auto show on/off* pad or on the
  Live page.
- While a **hold pad** is pressed, the auto show, cue list and drop preset pause; afterwards they
  carry on. Whatever is held is never stored permanently.
- While a pad is active, the **Live page** shows a note “pad “…” is active” with **Release**: the
  room light returns to its previous value, a pad's blackout, cue list or auto show switches off and
  a held pad is let go. Preset, effect or color stay as they are – but the pad no longer lights up
  until it is pressed again.
- If the lights are currently **controlled from outside** (sync slave or PC control via Art‑Net/sACN),
  pads only switch the room light; the page shows a notice.
- A pad press counts as interaction: it wakes the controller from standby.

### 4.3 Assigning pads

1. Tap **Edit** – free pads show a **+**.
2. Tap a pad. Its settings appear below:
   - **Name** (up to 16 characters, emoji allowed) and **color** of the pad,
   - **Light action** with preset, effect or color selection,
   - **Behavior**: latch or hold (fixed for strobe/flash and cue list/auto show),
   - **Room light**: *don't change*, *Off* or *dim to …* 1–100 %.
   - **Master**: *don't change* or *set to …* 0–255. Applied after the light action, so it also wins
     over a preset's master. A hold pad only changes it while pressed. The pad then shows e.g. "M 180".
   - **Drop detection**: *don't change*, *on* or *off* – e.g. a schlager pad without drops, an EDM
     pad with drops. A hold pad only switches it while pressed.
3. **Apply** saves it in the controller right away; all devices see the new assignment.
   **Clear pad** frees the pad again.
4. **Done** ends editing.

A pad with only a room light value, master or drop choice (no light action) is allowed.

The assignment is kept in the controller's settings memory and survives updates via Wi‑Fi, GitHub
or USB (firmware/web UI). Only the full image `…-komplett.bin` at address 0x0 erases all settings
(meant for new controllers) – download a backup first. If the same pad was changed on
another device in the meantime, the page asks before overwriting.

### 4.4 Room light via Home Assistant

The controller does not dim the room lamps itself; it reports the value via **MQTT** to Home
Assistant (topic `<MQTT topic>/room`, e.g. `dmxcontroller/room`, payload `{"brightness": 20}`,
0 = off). An automation in Home Assistant does the rest:

1. Set up MQTT in the controller (→ [9.6](#96-mqtt--home-assistant)).
2. On the Pads page open **Set up the room light in Home Assistant** – it contains the ready‑made
   automation with the correct topic.
3. In Home Assistant: *Settings → Automations → New automation → ⋮ → Edit in YAML*, paste it, replace
   `light.wohnzimmer` with your own lamps, save.

**Back to the state before:** on the first dimming Home Assistant remembers the state of the lamps.
Tap the lit pad **again** (or release a hold pad) and the lamps return to exactly that state; the
footer then shows "restored". If you set up the automation before this feature, paste it once again.

The message is not retained: when Home Assistant restarts it does not repeat old commands. More:
[Room light via Home Assistant](../home-assistant-raumlicht.md) (German).

In addition, every assigned **latched pad appears as a button** in Home Assistant (device
"DMX Controller"), and the sensor **"Aktive Taste"** (active pad) shows which pad is lit – so pads can
also be triggered from automations or by voice.

---

## 5. Lamps & DMX

Which lamps are at which DMX address and how their channels are laid out. Changes to lamps and
types only apply after **Save** (bar at the bottom; **Discard** undoes them).

![Lamps & DMX](img/en/lamps.png)

### 5.1 Lamps

- **Add lamps:** name, type, start address and count. Several lamps are numbered (PAR 1, PAR 2 …)
  and get consecutive addresses without gaps.
- In the list you can change name, type, start address and **group**.
- **▲ ▼** change the order – it is also the order used by chases.
- **Find** makes the lamp flash white, **Test** shows red, green, blue, white and everything in turn.
- **Copy** adds an identical lamp right after it (at the next free address), **✕** deletes it.
- **Renumber addresses** closes gaps in the address assignment.

### 5.2 Address map

The map shows all 512 DMX channels (one row = 32 channels), colored per lamp. Overlaps are marked red.
Tapping a channel jumps to the lamp in the list. Normally only the used rows are shown –
**Show all 512 channels** shows the whole range.

### 5.3 Lamp types

A lamp type describes a device model: on which channel dimmer, red, green, blue, white, pan/tilt,
gobo etc. are – exactly as in the lamp's manual (1 = first channel). Channels without a function
(e.g. the lamp's strobe or mode channel) are sent as 0.

22 **templates** cover typical devices: RGB/RGBW, PARs with 5–10 channels (also with amber/UV)
and moving heads (spot, mini wash, wash, beam). They are listed right in the type selection when
**adding** lamps – picking one sets up the type automatically – and under **New lamp type** as a
starting point for your own types. The channel order is in the template's name; compare it with the
lamp's manual and adjust it with **Edit** if needed.
**Edit** opens an existing type, **✕** deletes it (only when no lamp uses it).

### 5.4 Fog machine

DMX channel (0 = none), strength, burst duration on a drop and automatic fog every X minutes for
Y seconds. These values are saved **immediately**. The fog channel is independent of master and
blackout. Whether to fog on drops is set on the Live page.

---

## 6. Chase editor

Paint your own chases: **row = step, column = lamp**. They then appear as effects (★) on the Live
page and the Pads page. The editor is not in the menu: open it from the effect library on the Live
page next to the chases with **✎ Draw …**.

![Chase editor](img/en/chase.png)

1. Choose one of the 4 slots, give it a name, set the number of **lamps** (up to 8) and **steps**
   (up to 16).
2. Pick a brush color and tap or swipe over the grid.
3. **smooth crossfade** blends between steps instead of jumping.
4. **Test** plays the pattern on the lamps, **Save** stores it.

**Chase pattern** fills the grid with a simple running light in the brush color, **All black**
clears it. If there are more lamps than columns, the pattern repeats. The tempo comes from the speed
slider or "On beat".

---

## 7. Moving head

Only visible when a moving head has been added on the *Lamps* page.

![Moving head](img/en/mh.png)

- **Select a head** and aim it with the **joystick**.
- **POINT A (start)** and **POINT B (end)** define the movement range.
- **MOTOR TEST** moves the selected head on the beat (120 BPM) as a test until pressed again.
- **BPM AUTO** moves the heads with the music. Patterns: circle, figure eight, pan, nod or random
  positions – **Heads offset (wave)** gives a wave instead of moving in sync.
- **Positions:** save the current position of all heads under a name (up to 8) and recall it later
  (turns BPM auto off for those heads).
- Corner points, positions and extra channels belong to the lamp, not to its name: renaming or
  moving it on the Lamps page keeps them. If a position shows **⚠**, it comes from an older
  firmware and several lamps had the same name – aim the heads and save the position again.
- **Extra channels** of the selected head: gobo, color wheel, prism, focus.

---

## 8. DMX monitor

Shows live what the controller sends on every channel (colored by function) and the load of the two
processor cores. **Pause** freezes the display.

![DMX monitor](img/en/monitor.png)

**Channel test:** set single DMX channels by hand – handy for trying out a new lamp before its type
exists. The values override the effects and end 2 minutes after the last change or with **Reset all**.

---

## 9. System

Network, access, schedule, connections to other devices and maintenance.

![System](img/en/system.png)

### 9.1 Wi-Fi

Scan networks, enter SSID and password, **Connect & restart**. If the connection fails, the
controller opens its hotspot again after one minute. To change or delete the Wi‑Fi the browser asks
for the update login (not needed via the hotspot).

### 9.2 Access & passwords

- **Require a password:** protects all pages. The browser asks once for user and password; update
  and backup then use this password as well.
- **Update and hotspot password:** factory defaults `admin` / `dmxupdate` and `12345678` – please
  change them. The update password also applies to uploads from PlatformIO.
- **Forgot the password?** Hold a **tap button** (factory setting GPIO 14) while powering on: password
  protection is off, update and hotspot passwords are back to the factory defaults
  (→ [emergency reset](#emergency-reset-forgotten-password)).

### 9.3 Schedule

Lights only at certain times (**on from** / **off from**, also across midnight), optionally with a
preset **when turning on**. The time comes from the internet; without a time the lights stay on.
Outside the window everything is dark – on the Live page **Turn on now** overrides this until the
next change.

### 9.4 PC control (Art-Net / sACN)

Allows control by lighting software such as QLC+. In the software, set an Art‑Net or E1.31 output to
the controller's IP and the same **universe** (universe 1 = Art‑Net universe 0 or sACN universe 1).
While data arrives the PC controls the lamps (only blackout and strobe still work); 3 s after the
last packet the effects take over again.

### 9.5 Synchronize several controllers

One controller is the **master**, the others are **slaves** – same **group**, same Wi‑Fi. The master
sends beat, tempo, effect, colors, palette, blackout, strobe and drops via ESP‑NOW; the slaves apply
them to their own lamps. If the master fails, a slave works on its own again after 1.5 s.

### 9.6 MQTT / Home Assistant

Tick **Use MQTT**, enter broker (IP or name), port, user, password and topic, **Save MQTT**. The
status shows whether the connection is up. You need an MQTT broker, e.g. the Mosquitto add‑on in
Home Assistant.

Home Assistant finds the controller automatically and creates:

| In Home Assistant | Meaning |
|---|---|
| **Light** | on/off = blackout, brightness = master, color, effects |
| **Preset** (select) | recall a preset / current preset |
| **BPM** (sensor) | detected tempo |
| **Buttons** for each assigned latched pad | trigger the pad (→ [4.4](#44-room-light-via-home-assistant)) |
| **Aktive Taste** (sensor) | name of the lit pad |

### 9.7 Microphone, standby, device, version, maintenance

- **Calibrate microphone …** – recommended once per room:
  1. Music off, room quiet: **Measure silence (3 s)**
  2. Music as loud as at the party: **Measure music (8 s)**
  3. **Apply**
- **Audio noise gate:** sensitivity in % of the calibrated threshold (100 = calibrated,
  higher = only reacts to louder sound).
- **Standby after … without music:** when no music plays for that long, the controller switches to a
  calm scene (chosen preset or just dimmed). When the music returns it continues where it was. If
  someone changes something in the meantime, their setting stays.
- **Turn display off after …:** protects the OLED from burn‑in; it is dimmed after half the time.
  Music, interaction or a button wake it up.
- **Version:** installed firmware and interface, **Check for updates**.
- **Delete saved Wi‑Fi:** the controller then restarts with its hotspot.

### 9.8 Connections (pins)

Set which GPIOs the microphone, DMX module, display and buttons are connected to – useful for a
different ESP32 board or your own circuit board. The factory layout is the one in the
[README](../../Readme.en.md#pinout).

![Connections (pins)](img/en/system-pins.png)

- **Microphone (I2S):** WS, SCK and SD of the microphone.
- **DMX:** **TX** to the DI input of the RS485 module, **Enable** to DE/RE. A MAX485 always needs
  Enable; “none” only for modules that switch the direction by themselves.
- **Display present:** off if no OLED is connected – SDA and SCL are then free, e.g. for buttons.
- **Buttons:** up to 8, each with pin and function (→ [chapter 11](#11-buttons-and-footswitches)).

Only pins that are safe to use on the ESP32 are offered (4, 5, 13, 14, 16–19, 21–23, 25–27, 32, 33;
with PSRAM without 16/17). GPIO 34–39 can only be inputs: they are offered only for microphone SD and
buttons and need a pull‑up resistor there. A pin used twice is marked red and **Save pins** is disabled.

**Save pins** restarts the controller (the lights go off briefly); it asks for the update login, via
the hotspot it works without. **Reset pins to factory** restores the factory layout. A backup contains
the pins, but on restore the device keeps its own – so a backup from a differently wired controller
does no harm.

---

## 10. Update & backup

The **Update** page (under *System → Maintenance* with **Update & backup**) asks for the update login (factory default `admin` / `dmxupdate`, or the
password‑protection login when that is on).

![Update & backup](img/en/update.png)

- **Update from GitHub:** shows the installed and the latest version. **Install** restarts the
  controller into an update mode: it downloads firmware and interface itself (internet required) and
  restarts. Lights and music pause for about a minute.
- **Upload firmware file / file system:** `firmware.bin` or `littlefs.bin` from a release or from
  PlatformIO. Always update firmware and interface together.
- **Back up settings:** **Download backup** saves all settings (lamps, presets, cue list, chases,
  pads …) as a file – without the Wi‑Fi password. Before every update the page downloads a backup
  automatically (can be switched off).
- **Restore backup:** loads such a file back; the controller restarts afterwards. The device's Wi‑Fi
  and passwords are kept.

Settings are kept across updates.

---

## 11. Buttons and footswitches

Up to 8 optional buttons or footswitches are each connected between GPIO and GND (no resistors
needed; on GPIO 34–39 add a pull‑up resistor, e.g. 10 kΩ to 3.3 V). Pin and function are set under
*System → Connections (pins)* (→ [9.8](#98-connections-pins)).

| Function | Effect |
|---|---|
| Strobe (hold) | strobe while held |
| Blackout on/off | toggles blackout |
| Fog (hold) | fog while held |
| Tap tempo | tap in the tempo |
| Next / previous preset | steps through the presets |
| Flash (hold) | all lamps white while held |
| Auto show on/off | toggles the auto show |
| Pad (Pads page) | triggers pad 1–16 of the [Pads page](#4-pads--moods-at-the-push-of-a-button); hold pads act while held |

Factory setting: 25 strobe, 26 blackout, 27 fog, 14 tap tempo, 13 next preset.

#### Emergency reset (forgotten password)

Holding a button with the function **Tap tempo** (not on GPIO 34–39) while powering on turns password
protection off and resets the update and hotspot passwords to the factory defaults. If there is no such
button, GPIO 14 is used – but only if GPIO 14 is not otherwise in use. The page shows which pin is the
emergency reset and warns if there is none – so best always assign a tap button. Without an emergency
reset, a forgotten password can only be fixed by flashing the firmware via USB and erasing the memory
(all settings are lost; make a backup beforehand). As long as you still know the password, or password
protection is off, **Reset pins to factory** is always available – via the hotspot even without the
update login.

---

## 12. Troubleshooting

| Problem | Solution |
|---|---|
| **Controller not reachable** | After one minute without Wi‑Fi it opens the hotspot `DMX-Controller` (http://192.168.4.1). `dmx-controller.local` does not work on every device – use the IP then (display or router). |
| **Lamps stay dark** | Check the notice bars on the Live page: blackout, master too low, schedule "off", PC control active. See in the monitor whether values are sent; check address and type with *Lamps → Test*. |
| **Wrong colors** | Compare the lamp type's channel layout with the lamp's manual; many lamps have several channel modes. |
| **Lights barely / too much react to music** | Calibrate the microphone again, adjust the noise gate. |
| **Lights change by themselves** | Auto show, cue list, standby, drop preset or schedule are active. |
| **Pads don't switch the lights** | Notice on the Pads page: lights are controlled from outside (sync slave or Art‑Net/sACN). If the preset is missing (⚠), assign the pad again. |
| **Room light does not react** | Footer of the Pads page: "MQTT connected"? In Home Assistant use *MQTT → Listen to a topic* on `dmxcontroller/room` and check the automation. |
| **Forgot the password** | Hold a tap button while powering on (factory setting GPIO 14, → [emergency reset](#emergency-reset-forgotten-password)). |
| **After changing pins: no sound, no DMX or display dark** | Compare the layout under *System → Connections (pins)* with the wiring, or **Reset pins to factory**. The web interface stays reachable even with wrong pins. |
| **Notice "saving failed"** | The controller retries automatically. If it stays, download a backup. A restart or power cut in the middle of saving does not leave a half-saved state either: at the next start the controller loads the last complete state and finishes saving it. |
