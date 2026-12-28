// Pads (page "Tasten"): assignment, normalizing, executing
#include "pads.h"
#include "state.h"
#include "netinput.h"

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
    p.drop = constrain(p.drop, -1, 1);
    p.master = constrain(p.master, -1, 255);
    cutUtf8(p.name, 16);
    cutUtf8(p.param, 24);
    if (p.act == PAD_COLOR && !isHexColor(p.param)) p.param = "#ffffff";
    if (p.act != PAD_PRESET && p.act != PAD_EFFECT && p.act != PAD_COLOR) p.param = "";
    if (!isHexColor(p.color)) p.color = "#4fc3f7";
    p.color.toLowerCase();
}

bool padUsed(const Pad &p) { return p.act != PAD_NONE || p.room >= 0 || p.drop >= 0 || p.master >= 0; }

// Room light: the latched pad whose value is active (-1 = none). Before the first dimming HA
// takes a snapshot of the lamps; "restore" brings that state back (second tap, hold release).
static int roomPad = -1;
static uint16_t releasedPads = 0;   // latched pads released on the Live page (bit n): dark until pressed
static bool roomSnap = false;   // HA holds a snapshot of the state before the dimming

static bool samePad(const Pad &a, const Pad &b) {
    return a.name == b.name && a.hold == b.hold && a.act == b.act && a.param == b.param && a.room == b.room &&
           a.drop == b.drop && a.master == b.master;
}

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
        o["drop"]  = p.drop;
        o["master"] = p.master;
    }
}

void padsFromJson(JsonArrayConst arr) {
    Pad before = roomPad >= 0 ? state.pads[roomPad] : Pad();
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
        p.drop  = o["drop"]  | -1;
        p.master = o["master"] | -1;
        normalizePad(p);
        state.pads[i++] = p;
    }
    for (; i < PAD_COUNT; i++) state.pads[i] = Pad();
    // the active room pad was changed: it no longer stands for the dimming
    if (roomPad >= 0 && !samePad(before, state.pads[roomPad])) roomPad = -1;
}

// ----------------------------------------------------
// Executing
// ----------------------------------------------------
bool (*padRoomHook)(int cmd) = nullptr;
volatile bool padRoomSnapLost = false;

bool padLightLocked() { return state.syncReceiving || netInputActive(); }

// Dim to value (0…100); the first dimming asks HA for a snapshot beforehand
static void sendRoom(int value) {
    if (padRoomSnapLost) { padRoomSnapLost = false; roomSnap = false; }
    int cmd = value | (roomSnap ? 0 : PAD_ROOM_SNAPSHOT);
    state.lastRoomSent = value;
    // the snapshot counts only once HA got it: a dimming lost while MQTT was down must not
    // leave HA with an old snapshot (restore would bring back some earlier state, e.g. "off")
    if (padRoomHook && padRoomHook(cmd)) roomSnap = true;
}

// Back to the state before the first dimming
static void restoreRoom() {
    roomPad = -1;
    roomSnap = false;
    state.lastRoomSent = PAD_ROOM_RESTORED;
    if (padRoomHook) padRoomHook(PAD_ROOM_RESTORE);
}

// Drop detection from a pad (same switch as /api/setDrop)
static void setDrop(bool on) {
    if (state.dropEnabled == on) return;
    state.dropEnabled = on;
    if (!on) state.drop = false;
    markStructureChanged();
}

static bool colorIs(const String &hex) {
    uint8_t r, g, b;
    hexToColor(hex, r, g, b);
    return state.colorR == r && state.colorG == g && state.colorB == b;
}

// A light action that sets a mood ends the blackout (the mood must be visible), the cue list
// and the auto show (stays off, Q17 a)
static void startMood() {
    state.blackout = false;
    state.cueRunning = false;
    if (state.autoShow) {
        state.autoShow = false;
        markConfigDirty();
    }
}

static void holdRebase(PadAction act);
static void holdRebaseDrop();
static bool lightLit(int n);

static void holdRebaseMaster();

// The pad's master value, after its light action (a preset brings its own master)
static void applyPadMaster(const Pad &p, bool save) {
    if (p.master < 0) return;
    state.master = p.master;
    if (save) markConfigDirty();
}

static PadResult padPressAction(int n);
PadResult padPress(int n) {
    PadResult r = padPressAction(n);
    if (r == PAD_OK) applyPadMaster(state.pads[n], true);
    // Tapped while another pad is held → this choice stays after the release
    if (r == PAD_OK) holdRebase(state.pads[n].act);
    if (r == PAD_OK && state.pads[n].drop >= 0) holdRebaseDrop();
    if (r == PAD_OK && state.pads[n].master >= 0) holdRebaseMaster();
    return r;
}

static PadResult padPressAction(int n) {
    if (n < 0 || n >= PAD_COUNT) return PAD_BAD;
    const Pad &p = state.pads[n];
    if (p.hold || !padUsed(p)) return PAD_BAD;
    releasedPads &= ~(1u << n);
    state.userTouched = true;
    state.lastUserMs = millis();
    if (p.room >= 0) {
        // Second tap on the lit pad: room light back (the light action runs as usual:
        // blackout/cue/auto show switch off, a preset or effect stays)
        bool lightOn = p.act == PAD_NONE || padLightLocked() || lightLit(n);
        if (roomPad == n && lightOn) {
            restoreRoom();
        } else {
            sendRoom(p.room);
            roomPad = n;
        }
    }
    if (p.drop >= 0) setDrop(p.drop == 1);
    if (p.act == PAD_NONE) return PAD_OK;
    if (padLightLocked()) return PAD_LOCKED;

    switch (p.act) {
    case PAD_PRESET: {
        int idx = findPreset(p.param);
        if (idx < 0) return PAD_MISSING;
        startMood();
        applyPreset(idx, true);
        break;
    }
    case PAD_EFFECT:
        startMood();
        if (state.currentEffect != p.param) state.fadeRequest = true;
        state.currentEffect = p.param;
        state.activePreset = -1;
        markConfigDirty();
        break;
    case PAD_COLOR:
        startMood();
        hexToColor(p.param, state.colorR, state.colorG, state.colorB);
        state.currentEffect = "static";
        state.activePreset = -1;
        state.fadeRequest = true;
        markConfigDirty();
        break;
    case PAD_BLACKOUT:
        state.blackout = !state.blackout;
        break;
    case PAD_CUE:
        if (state.cueRunning) {
            state.cueRunning = false;
        } else {
            if (state.cues.empty()) return PAD_MISSING;
            state.autoShow = false;   // Auto show and cue list are mutually exclusive
            state.cueRunning = true;
            state.cueRestart = true;
        }
        break;
    case PAD_AUTOSHOW:
        state.autoShow = !state.autoShow;
        if (state.autoShow) state.cueRunning = false;
        markConfigDirty();
        break;
    default:
        return PAD_BAD;
    }
    return PAD_OK;
}

// Is the pad's light action what the lamps show right now?
static bool lightLit(int n) {
    const Pad &p = state.pads[n];
    switch (p.act) {
    case PAD_PRESET: {
        int idx = findPreset(p.param);
        return idx >= 0 && state.activePreset == idx;
    }
    case PAD_EFFECT:   return state.currentEffect == p.param;
    case PAD_COLOR:    return state.currentEffect == "static" && colorIs(p.param);
    case PAD_BLACKOUT: return state.blackout;
    case PAD_CUE:      return state.cueRunning;
    case PAD_AUTOSHOW: return state.autoShow;
    default:           return false;
    }
}

bool padLit(int n) {
    const Pad &p = state.pads[n];
    if (p.hold) return padHeld() == n;
    if (releasedPads & (1u << n)) return false;
    if (p.room >= 0 && roomPad != n) return false;   // its room light is not the active one
    return p.act == PAD_NONE ? roomPad == n : lightLit(n);
}

// ----------------------------------------------------
// Hold pads
// ----------------------------------------------------
#define PAD_HOLD_KEEPALIVE_MS 600

static int heldPad = -1;
static PadAction heldAct = PAD_NONE;   // action of the held pad (the assignment may be saved meanwhile)
static unsigned long holdUntil = 0;
// State before the first held pad
static Preset holdSnap;
static bool snapBlackout = false;
static String snapPresetName;     // active preset by name (the list may change during the hold)
static bool holdRoomChanged = false;
static bool snapDrop = true;        // drop detection before the hold …
static bool holdDropChanged = false; // … changed by the held pad
static int snapMaster = 255;         // master before the hold …
static bool holdMasterChanged = false; // … changed by the held pad

int padHeld() { return heldPad; }

static String activePresetName() {
    int ap = state.activePreset;
    return (ap >= 0 && ap < (int)state.presets.size()) ? state.presets[ap].name : String();
}

static void releaseHold() {
    if (heldPad < 0) return;
    state.manualStrobeUntil = 0;
    state.manualFlashUntil = 0;
    // Strobe/flash/blackout/room only changed nothing else → no restore, so the lamps
    // switch back hard instead of fading out of the white
    PadAction act = heldAct;
    if (act == PAD_PRESET || act == PAD_EFFECT || act == PAD_COLOR) {
        applyPresetData(holdSnap, false);
        state.activePreset = snapPresetName.length() ? findPreset(snapPresetName) : -1;
    }
    state.blackout = snapBlackout;
    if (holdDropChanged) setDrop(snapDrop);
    holdDropChanged = false;
    if (holdMasterChanged) state.master = snapMaster;
    holdMasterChanged = false;
    // room light: back to the active latched pad's value, or to the state before the dimming
    if (holdRoomChanged) {
        if (roomPad >= 0 && state.pads[roomPad].room >= 0) sendRoom(state.pads[roomPad].room);
        else restoreRoom();
    }
    heldPad = -1;
    holdUntil = 0;
}

static void holdRebase(PadAction act) {
    if (heldPad < 0) return;
    if (act == PAD_PRESET || act == PAD_EFFECT || act == PAD_COLOR) {
        holdSnap = capturePreset("");
        snapPresetName = activePresetName();
        snapBlackout = false;   // the tapped mood ended the blackout: stays so after the release
    } else if (act == PAD_BLACKOUT) {
        snapBlackout = state.blackout;
    }
}

// A latched pad with a drop choice tapped during a hold: that choice stays after the release
static void holdRebaseDrop() {
    if (heldPad >= 0) snapDrop = state.dropEnabled;
}

// … the same for a master value
static void holdRebaseMaster() {
    if (heldPad >= 0) snapMaster = state.master;
}

PadResult padHold(int n, PadHoldMode mode) {
    if (n < 0 || n >= PAD_COUNT) return PAD_BAD;
    const Pad &p = state.pads[n];
    if (!p.hold || !padUsed(p)) return PAD_BAD;
    state.userTouched = true;
    state.lastUserMs = millis();

    if (mode == PAD_UP) {
        if (heldPad == n) releaseHold();
        return PAD_OK;
    }
    if (mode == PAD_KEEP && heldPad != n) return PAD_OK;   // late keepalive: don't grab again
    if (heldPad == n) {
        // Keepalive: only extend
        holdUntil = timerUntil(PAD_HOLD_KEEPALIVE_MS);
        if (p.act == PAD_STROBE && !padLightLocked()) state.manualStrobeUntil = holdUntil;
        if (p.act == PAD_FLASH && !padLightLocked()) state.manualFlashUntil = holdUntil;
        return PAD_OK;
    }
    if (heldPad < 0) {
        captureSaveBeforeHold();
        holdSnap = capturePreset("");
        snapBlackout = state.blackout;
        snapPresetName = activePresetName();
        holdRoomChanged = false;
        snapDrop = state.dropEnabled;
        holdDropChanged = false;
        snapMaster = state.master;
        holdMasterChanged = false;
    } else {
        // Another pad was held: back to the original state first (snapshot stays), then the new pad
        releaseHold();
        holdRoomChanged = false;
    }
    heldPad = n;
    heldAct = p.act;
    holdUntil = timerUntil(PAD_HOLD_KEEPALIVE_MS);

    if (p.room >= 0) {
        sendRoom(p.room);
        holdRoomChanged = true;
    }
    if (p.drop >= 0) {
        setDrop(p.drop == 1);
        holdDropChanged = true;
    }
    if (p.master >= 0) holdMasterChanged = true;   // set after the light action, not saved
    if (p.act == PAD_NONE) { applyPadMaster(p, false); return PAD_OK; }
    if (padLightLocked()) return PAD_LOCKED;

    switch (p.act) {
    case PAD_PRESET: {
        int idx = findPreset(p.param);
        if (idx < 0) return PAD_MISSING;
        applyPreset(idx, false);
        state.blackout = false;   // visible while held (release restores the blackout)
        break;
    }
    case PAD_EFFECT:
        if (state.currentEffect != p.param) state.fadeRequest = true;
        state.currentEffect = p.param;
        state.activePreset = -1;
        state.blackout = false;
        break;
    case PAD_COLOR:
        hexToColor(p.param, state.colorR, state.colorG, state.colorB);
        state.currentEffect = "static";
        state.activePreset = -1;
        state.fadeRequest = true;
        state.blackout = false;
        break;
    case PAD_BLACKOUT: state.blackout = true; break;
    case PAD_STROBE:   state.manualStrobeUntil = holdUntil; break;
    case PAD_FLASH:    state.manualFlashUntil = holdUntil; break;
    default: return PAD_BAD;
    }
    applyPadMaster(p, false);
    return PAD_OK;
}

void padReleaseAll() {
    releaseHold();
    for (int n = 0; n < PAD_COUNT; n++) {
        const Pad &p = state.pads[n];
        if (p.hold || !padLit(n)) continue;
        if (roomPad == n) restoreRoom();
        switch (p.act) {
        case PAD_BLACKOUT: state.blackout = false; break;
        case PAD_CUE:      state.cueRunning = false; break;
        case PAD_AUTOSHOW: state.autoShow = false; markConfigDirty(); break;
        default: break;
        }
        if (padLit(n)) releasedPads |= 1u << n;   // the mood stays, the pad goes dark
    }
}

void handlePadHold() {
    if (heldPad >= 0 && !timerActive(holdUntil)) releaseHold();
}
