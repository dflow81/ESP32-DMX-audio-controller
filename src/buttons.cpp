#include <Arduino.h>
#include "buttons.h"
#include "state.h"

#define DEBOUNCE_MS     30
#define HOLD_REFRESH_MS 150   // strobe/fog/flash keep running while held
#define PAD_KEEP_MS     250   // keepalive for held pads (they end 600 ms without one)

struct Button {
    ButtonCfg cfg;
    bool pressed;            // debounced state
    bool lastRaw;
    unsigned long changedMs;
    bool padHolding;         // this button holds a hold pad
    unsigned long padKeepMs;
};

static Button buttons[PIN_BUTTONS];
static int buttonCount = 0;

void setupButtons() {
    buttonCount = 0;
    for (const ButtonCfg &c : state.pins.buttons) {
        if (c.pin < 0) continue;
        Button &b = buttons[buttonCount++];
        b = Button();
        b.cfg = c;
        // 34–39 have no internal pull-up (external resistor needed)
        pinMode(c.pin, c.pin >= 34 ? INPUT : INPUT_PULLUP);
    }
}

static void stepPreset(int dir) {
    StateLock lock;
    int n = state.presets.size();
    if (n == 0) return;
    int cur = state.lastPresetIndex;
    if (cur < 0 || cur >= n) cur = dir > 0 ? -1 : 0;   // none active: next → first, previous → last
    int i = ((cur + dir) % n + n) % n;
    applyPreset(i, true);
}

// Once on press
static void onPress(Button &b) {
    state.lastUserMs = millis();
    switch (b.cfg.fn) {
        case BF_BLACKOUT:
            state.blackout = !state.blackout;
            break;
        case BF_TAP:
            registerTap();
            break;
        case BF_NEXT:
            stepPreset(1);
            break;
        case BF_PREV:
            stepPreset(-1);
            break;
        case BF_AUTOSHOW: {
            StateLock lock;
            state.autoShow = !state.autoShow;
            if (state.autoShow) state.cueRunning = false;   // mutually exclusive
            markConfigDirty();
            break;
        }
        case BF_PAD: {
            StateLock lock;
            int n = b.cfg.pad;
            if (state.pads[n].hold) {
                b.padHolding = padHold(n, PAD_DOWN) == PAD_OK;
                b.padKeepMs = millis();
            } else {
                padPress(n);
            }
            break;
        }
        default:
            break;
    }
}

static void onRelease(Button &b) {
    if (b.padHolding) {
        StateLock lock;
        padHold(b.cfg.pad, PAD_UP);
        b.padHolding = false;
    }
}

void handleButtons() {
    unsigned long now = millis();
    for (int i = 0; i < buttonCount; i++) {
        Button &b = buttons[i];
        bool raw = digitalRead(b.cfg.pin) == LOW;   // pressed = pulled to GND
        if (raw != b.lastRaw) {
            b.lastRaw = raw;
            b.changedMs = now;
        }
        if (raw != b.pressed && now - b.changedMs >= DEBOUNCE_MS) {
            b.pressed = raw;
            if (b.pressed) onPress(b);
            else onRelease(b);
        }

        // Keep refreshing the hold functions (they end shortly after release)
        if (b.pressed) {
            if (b.cfg.fn == BF_STROBE) state.manualStrobeUntil = timerUntil(HOLD_REFRESH_MS);
            if (b.cfg.fn == BF_FOG)    state.manualFogUntil = timerUntil(HOLD_REFRESH_MS);
            if (b.cfg.fn == BF_FLASH)  state.manualFlashUntil = timerUntil(HOLD_REFRESH_MS);
            if (b.padHolding && now - b.padKeepMs >= PAD_KEEP_MS) {
                StateLock lock;
                b.padKeepMs = now;
                b.padHolding = padHold(b.cfg.pad, PAD_KEEP) == PAD_OK;
            }
            state.lastUserMs = now;
        }
    }
}
