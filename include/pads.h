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
};

// Fixes a pad's values: strobe/flash only hold, cue/auto show only latch, limits
void normalizePad(Pad &p);
bool padUsed(const Pad &p);
// Assignment ⇄ JSON (caller holds the StateLock)
void padsToJson(JsonArray arr);
void padsFromJson(JsonArrayConst arr);
