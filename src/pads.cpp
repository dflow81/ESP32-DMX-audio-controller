// Pads (page "Tasten"): assignment, normalizing, executing
#include "pads.h"
#include "state.h"

static const char *const ACT_NAMES[] = {"none", "preset", "effect", "color", "strobe",
                                        "blackout", "flash", "cue", "autoshow"};
static const int ACT_COUNT = sizeof(ACT_NAMES) / sizeof(ACT_NAMES[0]);

static PadAction actFromName(const String &s) {
    for (int i = 0; i < ACT_COUNT; i++)
        if (s == ACT_NAMES[i]) return (PadAction)i;
    return PAD_NONE;
}

static bool isHexColor(const String &c) {
    if (c.length() != 7 || c[0] != '#') return false;
    for (int i = 1; i < 7; i++)
        if (!isxdigit((unsigned char)c[i])) return false;
    return true;
}

// Cuts a UTF-8 string to at most maxChars characters (never in the middle of a character)
static void cutUtf8(String &s, unsigned maxChars) {
    unsigned chars = 0;
    for (unsigned i = 0; i < s.length(); i++) {
        if (((uint8_t)s[i] & 0xC0) != 0x80) {
            if (chars == maxChars) { s.remove(i); return; }
            chars++;
        }
    }
}

void normalizePad(Pad &p) {
    if (p.act == PAD_STROBE || p.act == PAD_FLASH) p.hold = true;
    if (p.act == PAD_CUE || p.act == PAD_AUTOSHOW) p.hold = false;
    p.room = constrain(p.room, -1, 100);
    cutUtf8(p.name, 16);
    cutUtf8(p.param, 24);
    if (p.act == PAD_COLOR && !isHexColor(p.param)) p.param = "#ffffff";
    if (p.act != PAD_PRESET && p.act != PAD_EFFECT && p.act != PAD_COLOR) p.param = "";
    if (!isHexColor(p.color)) p.color = "#4fc3f7";
    p.color.toLowerCase();
}

bool padUsed(const Pad &p) { return p.act != PAD_NONE || p.room >= 0; }

void padsToJson(JsonArray arr) {
    for (int i = 0; i < PAD_COUNT; i++) {
        const Pad &p = state.pads[i];
        JsonObject o = arr.add<JsonObject>();
        o["name"]  = p.name;
        o["color"] = p.color;
        o["hold"]  = p.hold;
        o["act"]   = ACT_NAMES[p.act];
        o["param"] = p.param;
        o["room"]  = p.room;
    }
}

void padsFromJson(JsonArrayConst arr) {
    int i = 0;
    for (JsonObjectConst o : arr) {
        if (i >= PAD_COUNT) break;
        Pad p;
        p.name  = o["name"]  | "";
        p.color = o["color"] | "#4fc3f7";
        p.hold  = o["hold"]  | false;
        p.act   = actFromName(o["act"] | "none");
        p.param = o["param"] | "";
        p.room  = o["room"]  | -1;
        normalizePad(p);
        state.pads[i++] = p;
    }
    for (; i < PAD_COUNT; i++) state.pads[i] = Pad();
}
