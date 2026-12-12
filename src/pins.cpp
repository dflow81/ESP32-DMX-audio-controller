#include "pins.h"
#include <stdio.h>
#include <string.h>

static const char *const FN_NAMES[BF_COUNT] = {
    "strobe", "blackout", "fog", "tap", "next", "prev", "flash", "autoshow", "pad"};

PinConfig pinDefaults() {
    PinConfig c;
    c.micWs = 5; c.micSck = 18; c.micSd = 19;
    c.dmxTx = 32; c.dmxEn = 33;
    c.displayOn = true; c.sda = 22; c.scl = 21;
    c.buttons[0] = {25, BF_STROBE, 0};
    c.buttons[1] = {26, BF_BLACKOUT, 0};
    c.buttons[2] = {27, BF_FOG, 0};
    c.buttons[3] = {14, BF_TAP, 0};
    c.buttons[4] = {13, BF_NEXT, 0};
    return c;
}

bool pinAllowed(int pin, PinRole role, bool psram) {
    static const int8_t SAFE[] = {4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33};
    if (psram && (pin == 16 || pin == 17)) return false;   // PSRAM uses them
    for (int8_t p : SAFE) if (p == pin) return true;
    return role == ROLE_IN && pin >= 34 && pin <= 39;      // input only, no pull-up
}

// --- Validation ---
struct Use { int pin; const char *what; PinRole role; };

static int collectUses(const PinConfig &c, Use *u, char names[PIN_BUTTONS][12]) {
    int n = 0;
    u[n++] = {c.micWs, "Mikrofon WS", ROLE_OUT};
    u[n++] = {c.micSck, "Mikrofon SCK", ROLE_OUT};
    u[n++] = {c.micSd, "Mikrofon SD", ROLE_IN};
    u[n++] = {c.dmxTx, "DMX TX", ROLE_OUT};
    if (c.dmxEn != -1) u[n++] = {c.dmxEn, "DMX Enable", ROLE_OUT};
    if (c.displayOn) {
        u[n++] = {c.sda, "Display SDA", ROLE_OUT};
        u[n++] = {c.scl, "Display SCL", ROLE_OUT};
    }
    for (int i = 0; i < PIN_BUTTONS; i++) {
        if (c.buttons[i].pin == -1) continue;
        snprintf(names[i], sizeof(names[i]), "Taster %d", i + 1);
        u[n++] = {c.buttons[i].pin, names[i], ROLE_IN};
    }
    return n;
}

const char *validatePins(const PinConfig &c, bool psram) {
    static char msg[96];
    Use u[7 + PIN_BUTTONS];
    char names[PIN_BUTTONS][12];
    int n = collectUses(c, u, names);
    for (int i = 0; i < n; i++) {
        int p = u[i].pin;
        if (p >= 34 && p <= 39 && u[i].role == ROLE_OUT) {
            snprintf(msg, sizeof msg, "%s: GPIO %d kann nur Eingang (nur Mikrofon SD oder Taster)",
                     u[i].what, p);
            return msg;
        }
        if (!pinAllowed(p, u[i].role, psram)) {
            if (p < 0) snprintf(msg, sizeof msg, "%s: kein Pin gewählt", u[i].what);
            else snprintf(msg, sizeof msg, "%s: GPIO %d ist nicht erlaubt", u[i].what, p);
            return msg;
        }
        for (int j = 0; j < i; j++) {
            if (u[j].pin == p) {
                snprintf(msg, sizeof msg, "GPIO %d ist doppelt belegt (%s und %s)", p, u[j].what,
                         u[i].what);
                return msg;
            }
        }
    }
    for (auto &b : c.buttons) {
        if (b.pin == -1) continue;
        if (b.fn >= BF_COUNT || (b.fn == BF_PAD && b.pad > 15)) return "Taster: ungültige Funktion";
    }
    return nullptr;
}

// --- JSON ---
void pinsToJson(const PinConfig &c, JsonObject o) {
    o["micWs"] = c.micWs; o["micSck"] = c.micSck; o["micSd"] = c.micSd;
    o["dmxTx"] = c.dmxTx; o["dmxEn"] = c.dmxEn;
    o["display"] = c.displayOn; o["sda"] = c.sda; o["scl"] = c.scl;
    JsonArray arr = o["buttons"].to<JsonArray>();
    for (auto &b : c.buttons) {
        if (b.pin == -1 || b.fn >= BF_COUNT) continue;
        JsonObject e = arr.add<JsonObject>();
        e["pin"] = b.pin;
        e["fn"] = FN_NAMES[b.fn];
        if (b.fn == BF_PAD) e["pad"] = b.pad + 1;
    }
}

static bool readPin(JsonObjectConst o, const char *key, int8_t &out) {
    JsonVariantConst v = o[key];
    if (!v.is<int>()) return false;
    int p = v.as<int>();
    if (p < -1 || p > 39) return false;
    out = (int8_t)p;
    return true;
}

bool pinsFromJson(JsonObjectConst o, PinConfig &out) {
    PinConfig c;
    if (o.isNull()) return false;
    if (!readPin(o, "micWs", c.micWs) || !readPin(o, "micSck", c.micSck) ||
        !readPin(o, "micSd", c.micSd) || !readPin(o, "dmxTx", c.dmxTx) ||
        !readPin(o, "dmxEn", c.dmxEn) || !readPin(o, "sda", c.sda) || !readPin(o, "scl", c.scl))
        return false;
    if (!o["display"].is<bool>()) return false;
    c.displayOn = o["display"].as<bool>();
    JsonArrayConst arr = o["buttons"];
    if (arr.isNull() || arr.size() > PIN_BUTTONS) return false;
    int i = 0;
    for (JsonObjectConst e : arr) {
        if (e.isNull()) return false;
        ButtonCfg b;
        if (!readPin(e, "pin", b.pin) || b.pin < 0) return false;
        const char *fn = e["fn"] | "";
        int f = 0;
        while (f < BF_COUNT && strcmp(fn, FN_NAMES[f]) != 0) f++;
        if (f == BF_COUNT) return false;
        b.fn = (BtnFunc)f;
        if (b.fn == BF_PAD) {
            if (!e["pad"].is<int>()) return false;
            int pad = e["pad"].as<int>();
            if (pad < 1 || pad > 16) return false;
            b.pad = (uint8_t)(pad - 1);
        }
        c.buttons[i++] = b;
    }
    if (i != (int)arr.size()) return false;   // non-object entries
    out = c;
    return true;
}

PinConfig loadPinsOrDefault(JsonVariantConst v, bool psram, bool *reset) {
    *reset = false;
    if (v.isNull()) return pinDefaults();
    PinConfig c;
    if (!pinsFromJson(v.as<JsonObjectConst>(), c) || validatePins(c, psram) != nullptr) {
        *reset = true;
        return pinDefaults();
    }
    return c;
}

// --- Escape hatch ---
int escapePins(const PinConfig &c, int8_t out[PIN_BUTTONS]) {
    int n = 0;
    for (auto &b : c.buttons)
        if (b.pin >= 0 && b.pin < 34 && b.fn == BF_TAP) out[n++] = b.pin;
    if (n) return n;
    // No usable tap button: GPIO 14 only if nothing else uses it
    Use u[7 + PIN_BUTTONS];
    char names[PIN_BUTTONS][12];
    int cnt = collectUses(c, u, names);
    for (int i = 0; i < cnt; i++) if (u[i].pin == 14) return 0;
    out[0] = 14;
    return 1;
}
