// Host tests for the pin module (no ESP32 needed):
//   g++ -std=c++17 -Wall -Iinclude -I.pio/libdeps/esp32dev/ArduinoJson/src
//     + tools/pins_test.cpp src/pins.cpp -o pins_test && ./pins_test
#include <stdio.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include "pins.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static bool contains(const char *s, const char *part) { return s && strstr(s, part); }

static std::vector<int> esc(const PinConfig &c) {
    int8_t out[PIN_BUTTONS];
    int n = escapePins(c, out);
    std::vector<int> v(out, out + n);
    std::sort(v.begin(), v.end());
    return v;
}

static void clearButtons(PinConfig &c) {
    for (auto &b : c.buttons) b = ButtonCfg();
}

static void defaults_are_todays_layout() {
    PinConfig c = pinDefaults();
    CHECK(c.micWs == 5 && c.micSck == 18 && c.micSd == 19);
    CHECK(c.dmxTx == 32 && c.dmxEn == 33);
    CHECK(c.displayOn && c.sda == 22 && c.scl == 21);
    CHECK(c.buttons[0].pin == 25 && c.buttons[0].fn == BF_STROBE);
    CHECK(c.buttons[1].pin == 26 && c.buttons[1].fn == BF_BLACKOUT);
    CHECK(c.buttons[2].pin == 27 && c.buttons[2].fn == BF_FOG);
    CHECK(c.buttons[3].pin == 14 && c.buttons[3].fn == BF_TAP);
    CHECK(c.buttons[4].pin == 13 && c.buttons[4].fn == BF_NEXT);
    for (int i = 5; i < PIN_BUTTONS; i++) CHECK(c.buttons[i].pin == -1);
    CHECK(validatePins(c, false) == nullptr);
    CHECK(validatePins(c, true) == nullptr);
}

static void allowed_pins() {
    const int ok[] = {4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33};
    for (int p : ok) { CHECK(pinAllowed(p, ROLE_OUT, false)); CHECK(pinAllowed(p, ROLE_IN, false)); }
    const int bad[] = {-1, 0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 15, 20, 24, 28, 31, 40, 100};
    for (int p : bad) { CHECK(!pinAllowed(p, ROLE_OUT, false)); CHECK(!pinAllowed(p, ROLE_IN, false)); }
    for (int p = 34; p <= 39; p++) { CHECK(!pinAllowed(p, ROLE_OUT, false)); CHECK(pinAllowed(p, ROLE_IN, false)); }
    CHECK(!pinAllowed(16, ROLE_OUT, true) && !pinAllowed(17, ROLE_IN, true));
    CHECK(pinAllowed(18, ROLE_OUT, true));
}

static void rejects_conflict() {
    PinConfig c = pinDefaults();
    c.micSd = 32;
    CHECK(contains(validatePins(c, false), "doppelt"));
    c = pinDefaults();
    c.buttons[5].pin = 18; c.buttons[5].fn = BF_PREV;
    CHECK(contains(validatePins(c, false), "doppelt"));
    c = pinDefaults();
    c.buttons[1].pin = 25;   // two buttons on one pin
    CHECK(contains(validatePins(c, false), "doppelt"));
}

static void display_off_frees_i2c() {
    PinConfig c = pinDefaults();
    c.buttons[5].pin = 22; c.buttons[5].fn = BF_PREV;
    c.buttons[6].pin = 21; c.buttons[6].fn = BF_FLASH;
    CHECK(validatePins(c, false) != nullptr);
    c.displayOn = false;
    CHECK(validatePins(c, false) == nullptr);
    c.sda = 12;              // ignored while the display is off
    CHECK(validatePins(c, false) == nullptr);
}

static void rejects_input_only_for_output() {
    PinConfig c = pinDefaults();
    c.dmxTx = 34;
    CHECK(contains(validatePins(c, false), "Eingang"));
    c = pinDefaults(); c.micSd = 34;
    CHECK(validatePins(c, false) == nullptr);
    c = pinDefaults(); c.buttons[5].pin = 36; c.buttons[5].fn = BF_TAP;
    CHECK(validatePins(c, false) == nullptr);
    c = pinDefaults(); c.dmxTx = 12;
    CHECK(contains(validatePins(c, false), "nicht erlaubt"));
    c = pinDefaults(); c.micSck = 16;
    CHECK(validatePins(c, false) == nullptr);
    CHECK(validatePins(c, true) != nullptr);
}

static void dmx_en_none_ok() {
    PinConfig c = pinDefaults();
    c.dmxEn = -1;
    CHECK(validatePins(c, false) == nullptr);
    c = pinDefaults(); c.micWs = -1;
    CHECK(validatePins(c, false) != nullptr);
    c = pinDefaults(); c.dmxTx = -1;
    CHECK(validatePins(c, false) != nullptr);
}

static bool parse(const char *json, PinConfig &out) {
    JsonDocument d;
    if (deserializeJson(d, json)) return false;
    return pinsFromJson(d.as<JsonObjectConst>(), out);
}

#define BASE "\"micWs\":5,\"micSck\":18,\"micSd\":19,\"dmxTx\":32,\"dmxEn\":33,\"display\":true,\"sda\":22,\"scl\":21"

static void rejects_bad_json() {
    PinConfig c;
    CHECK(parse("{" BASE ",\"buttons\":[]}", c));
    CHECK(parse("{" BASE ",\"buttons\":[{\"pin\":4,\"fn\":\"pad\",\"pad\":16}]}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":4,\"fn\":\"xyz\"}]}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":4,\"fn\":\"pad\",\"pad\":0}]}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":4,\"fn\":\"pad\",\"pad\":17}]}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":4,\"fn\":\"pad\"}]}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":\"4\",\"fn\":\"tap\"}]}", c));
    CHECK(!parse("{\"micWs\":\"5\",\"micSck\":18,\"micSd\":19,\"dmxTx\":32,\"dmxEn\":33,"
                 "\"display\":true,\"sda\":22,\"scl\":21,\"buttons\":[]}", c));
    CHECK(!parse("{\"micSck\":18,\"micSd\":19,\"dmxTx\":32,\"dmxEn\":33,"
                 "\"display\":true,\"sda\":22,\"scl\":21,\"buttons\":[]}", c));
    CHECK(!parse("{" BASE "}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":4,\"fn\":\"tap\"},{\"pin\":5,\"fn\":\"tap\"},"
                 "{\"pin\":13,\"fn\":\"tap\"},{\"pin\":14,\"fn\":\"tap\"},{\"pin\":16,\"fn\":\"tap\"},"
                 "{\"pin\":17,\"fn\":\"tap\"},{\"pin\":23,\"fn\":\"tap\"},{\"pin\":25,\"fn\":\"tap\"},"
                 "{\"pin\":26,\"fn\":\"tap\"}]}", c));
    CHECK(!parse("{" BASE ",\"buttons\":[{\"pin\":4000,\"fn\":\"tap\"}]}", c));
}

static void json_roundtrip() {
    PinConfig c = pinDefaults();
    c.buttons[5].pin = 4; c.buttons[5].fn = BF_PAD; c.buttons[5].pad = 2;
    c.dmxEn = -1; c.displayOn = false;
    JsonDocument d;
    pinsToJson(c, d.to<JsonObject>());
    CHECK(d["buttons"][5]["pad"] == 3);
    CHECK(d["buttons"][5]["fn"] == "pad");
    CHECK(d["buttons"].size() == 6);
    PinConfig r;
    CHECK(pinsFromJson(d.as<JsonObjectConst>(), r));
    CHECK(r.buttons[5].pin == 4 && r.buttons[5].fn == BF_PAD && r.buttons[5].pad == 2);
    CHECK(r.dmxEn == -1 && !r.displayOn && r.sda == 22);
    CHECK(r.buttons[6].pin == -1);
}

static void missing_pins_gives_defaults() {
    JsonDocument d;
    bool reset = true;
    PinConfig c = loadPinsOrDefault(d["pins"], false, &reset);
    CHECK(!reset && c.dmxTx == 32 && c.buttons[3].pin == 14);
    PinConfig bad = pinDefaults();
    bad.dmxTx = 12;
    bad.micWs = 4;           // also changed: must NOT survive (whole reset)
    pinsToJson(bad, d["pins"].to<JsonObject>());
    c = loadPinsOrDefault(d["pins"], false, &reset);
    CHECK(reset && c.dmxTx == 32 && c.micWs == 5);
    d["pins"]["micWs"] = "x";
    c = loadPinsOrDefault(d["pins"], false, &reset);
    CHECK(reset && c.micWs == 5);
    PinConfig good = pinDefaults();
    good.micWs = 4;
    pinsToJson(good, d["pins"].to<JsonObject>());
    c = loadPinsOrDefault(d["pins"], false, &reset);
    CHECK(!reset && c.micWs == 4);
    good.micSck = 16;        // valid without PSRAM, not with
    pinsToJson(good, d["pins"].to<JsonObject>());
    c = loadPinsOrDefault(d["pins"], true, &reset);
    CHECK(reset && c.micSck == 18);
}

static void escape_tap_buttons() {
    PinConfig c = pinDefaults();
    CHECK(esc(c) == std::vector<int>({14}));
    clearButtons(c);
    c.buttons[0] = {4, BF_TAP, 0};
    c.buttons[1] = {23, BF_TAP, 0};
    CHECK(esc(c) == std::vector<int>({4, 23}));
    clearButtons(c);
    c.buttons[0] = {36, BF_TAP, 0};
    CHECK(esc(c) == std::vector<int>({14}));
    clearButtons(c);
    c.buttons[0] = {14, BF_STROBE, 0};
    CHECK(esc(c).empty());
    c = pinDefaults(); clearButtons(c);
    c.micWs = 14;
    CHECK(esc(c).empty());
    c = pinDefaults(); clearButtons(c);
    c.sda = 14;
    CHECK(esc(c).empty());
    c.displayOn = false;
    CHECK(esc(c) == std::vector<int>({14}));
    c = pinDefaults(); clearButtons(c);
    c.dmxEn = 14;
    CHECK(esc(c).empty());
}

int main() {
    struct { const char *name; void (*fn)(); } tests[] = {
        {"defaults_are_todays_layout", defaults_are_todays_layout},
        {"allowed_pins", allowed_pins},
        {"rejects_conflict", rejects_conflict},
        {"display_off_frees_i2c", display_off_frees_i2c},
        {"rejects_input_only_for_output", rejects_input_only_for_output},
        {"dmx_en_none_ok", dmx_en_none_ok},
        {"rejects_bad_json", rejects_bad_json},
        {"json_roundtrip", json_roundtrip},
        {"missing_pins_gives_defaults", missing_pins_gives_defaults},
        {"escape_tap_buttons", escape_tap_buttons},
    };
    for (auto &t : tests) {
        int before = fails;
        t.fn();
        printf("%-32s %s\n", t.name, fails == before ? "ok" : "FAIL");
    }
    printf(fails ? "\n%d Fehler\n" : "\nalle ok\n", fails);
    return fails ? 1 : 0;
}
