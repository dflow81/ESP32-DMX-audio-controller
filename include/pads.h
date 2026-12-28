#pragma once
// Freely assignable pads (page "Tasten"): one light action + optional room light value.
// Logic lives in the controller so the web page and Home Assistant trigger the same pads.
#include <Arduino.h>
#include <ArduinoJson.h>

#define PAD_COUNT 16

enum PadAction : uint8_t { PAD_NONE, PAD_PRESET, PAD_EFFECT, PAD_COLOR, PAD_STROBE,
                           PAD_BLACKOUT, PAD_FLASH, PAD_CUE, PAD_AUTOSHOW };

struct Pad {
    String name;
    String color = "#4fc3f7";
    bool hold = false;          // true = only active while held
    PadAction act = PAD_NONE;
    String param;               // preset name, effect name or "#rrggbb"
    int room = -1;              // room light: -1 = don't change, 0 = off, 1…100 %
    int drop = -1;              // drop detection: -1 = don't change, 0 = off, 1 = on
    int master = -1;            // master: -1 = don't change, 0…255 (after the light action)
};

// Fixes a pad's values: strobe/flash only hold, cue/auto show only latch, limits
void normalizePad(Pad &p);
bool padUsed(const Pad &p);
// Assignment ⇄ JSON (caller holds the StateLock)
void padsToJson(JsonArray arr);
void padsFromJson(JsonArrayConst arr);

// --- Executing (caller holds the StateLock) ---
enum PadResult { PAD_OK, PAD_BAD, PAD_MISSING, PAD_LOCKED };

// Latched pad n (0…15): room light first, then the light action. Hold pads → PAD_BAD.
PadResult padPress(int n);
// Pad currently "lit" (derived from the state; a released pad stays dark until pressed again)
bool padLit(int n);
// "Ausrasten" (Live page): ends what the active pads switched – room light back, blackout,
// cue list and auto show off, a held pad let go. A mood (preset/effect/color) stays but its pad
// no longer counts as active.
void padReleaseAll();
// Light controlled from outside (sync slave receiving, Art-Net/sACN) → light actions refused
bool padLightLocked();
// Set by mqtt.cpp: sends the room light value (0…100); nullptr = MQTT off.
// Called while the StateLock is held → must only note the value.
// Room light command for MQTT: 0…100 = brightness, | PAD_ROOM_SNAPSHOT = HA takes a snapshot
// of the lamps first; PAD_ROOM_RESTORE = back to that snapshot
#define PAD_ROOM_SNAPSHOT 0x100
#define PAD_ROOM_RESTORE  0x200
#define PAD_ROOM_RESTORED (-2)   // state.lastRoomSent after a restore
extern bool (*padRoomHook)(int cmd);   // false = not sent (MQTT not connected)
// Set by MQTT when a queued snapshot command never reached the broker (publish failed or
// dropped at a reconnect): the next dimming asks HA for a snapshot again
extern volatile bool padRoomSnapLost;

// Hold pad n: PAD_DOWN on press, PAD_KEEP every 250 ms while pressed, PAD_UP on release.
// The state before the first held pad is restored on release or after 600 ms without keepalive.
// A KEEP for a pad that is not held (arrived after UP or after the timeout) does nothing.
enum PadHoldMode { PAD_DOWN, PAD_KEEP, PAD_UP };
PadResult padHold(int n, PadHoldMode mode);
// Effect task, holding the StateLock: releases a held pad whose keepalive ran out
void handlePadHold();
int padHeld();   // held pad 0…15, -1 = none
