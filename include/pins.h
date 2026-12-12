#pragma once
// Pin assignment (page System → "Anschlüsse"): microphone, DMX, display and up to 8 buttons.
// Stored as object "pins" in the config, applied at boot (changing → restart).
// Deliberately without Arduino.h so tools/pins_test.cpp can test it on the PC.
#include <stdint.h>
#include <ArduinoJson.h>

#define PIN_BUTTONS 8

enum BtnFunc : uint8_t { BF_STROBE, BF_BLACKOUT, BF_FOG, BF_TAP, BF_NEXT, BF_PREV,
                         BF_FLASH, BF_AUTOSHOW, BF_PAD, BF_COUNT };

struct ButtonCfg {
    int8_t pin = -1;        // -1 = unused
    BtnFunc fn = BF_TAP;
    uint8_t pad = 0;        // 0…15, only for BF_PAD (1…16 in JSON)
    ButtonCfg() {}
    ButtonCfg(int8_t p, BtnFunc f, uint8_t pd = 0) : pin(p), fn(f), pad(pd) {}
};

struct PinConfig {
    int8_t micWs, micSck, micSd;   // I2S microphone
    int8_t dmxTx, dmxEn;           // dmxEn -1 = none (module switches direction itself)
    bool displayOn;                // false → I2C not started, sda/scl are free
    int8_t sda, scl;
    ButtonCfg buttons[PIN_BUTTONS];
};

enum PinRole { ROLE_OUT, ROLE_IN };   // ROLE_IN = microphone SD and buttons (34…39 allowed)

PinConfig pinDefaults();
bool pinAllowed(int pin, PinRole role, bool psram);
// nullptr = valid, otherwise a German message for the page
const char *validatePins(const PinConfig &c, bool psram);
void pinsToJson(const PinConfig &c, JsonObject o);
// false = wrong types / unknown function / too many buttons (not the pin rules)
bool pinsFromJson(JsonObjectConst o, PinConfig &out);
// Stored value → config; missing → defaults; anything invalid → all defaults, *reset = true
PinConfig loadPinsOrDefault(JsonVariantConst v, bool psram, bool *reset);
// Pins checked at boot for the escape hatch (button held → passwords reset); returns count
int escapePins(const PinConfig &c, int8_t out[PIN_BUTTONS]);
