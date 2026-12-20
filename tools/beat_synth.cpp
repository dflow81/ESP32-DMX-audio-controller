#include "beat_synth.h"
#include <math.h>
#include <string.h>
#include <string>

// ---------------- small helpers ----------------
static unsigned rngState = 12345;
static float rnd() {   // −1 … 1, deterministic
    rngState = rngState * 1664525u + 1013904223u;
    return (float)((rngState >> 8) & 0xFFFF) / 32768.0f - 1.0f;
}

struct Synth {
    std::vector<float> s;
    Truth t;
    double posMs = 0;   // end of the rendered part

    void ensure(double ms) {
        size_t n = (size_t)(ms * SYNTH_RATE / 1000.0) + 1;
        if (s.size() < n) s.resize(n, 0.0f);
    }
    size_t idx(double ms) const { return (size_t)(ms * SYNTH_RATE / 1000.0); }

    // Kick: sine 120 → 45 Hz with a short click, ~250 ms
    void kick(double ms, float amp, bool truth = true) {
        ensure(ms + 300);
        size_t i0 = idx(ms);
        double ph = 0;
        for (int i = 0; i < SYNTH_RATE * 0.3; i++) {
            double tt = (double)i / SYNTH_RATE;
            double f = 45 + 75 * exp(-tt / 0.03);
            ph += 2 * M_PI * f / SYNTH_RATE;
            float v = (float)(sin(ph) * exp(-tt / 0.12));
            if (tt < 0.004) v += 0.3f * rnd() * (float)(1 - tt / 0.004);   // click
            s[i0 + i] += amp * v;
        }
        if (truth) t.kicksMs.push_back(ms);
    }
    // Snare / clap: band noise + 180 Hz body
    void snare(double ms, float amp) {
        ensure(ms + 200);
        size_t i0 = idx(ms);
        float lp = 0, prev = 0;
        for (int i = 0; i < SYNTH_RATE * 0.18; i++) {
            double tt = (double)i / SYNTH_RATE;
            float n = rnd();
            lp += 0.3f * (n - lp);
            float band = lp - prev * 0.6f; prev = lp;
            float v = (float)((0.7 * band + 0.4 * sin(2 * M_PI * 180 * tt)) * exp(-tt / 0.05));
            s[i0 + i] += amp * v;
        }
    }
    // Hi-hat: high-pass noise, 40 ms
    void hat(double ms, float amp) {
        ensure(ms + 60);
        size_t i0 = idx(ms);
        float prev = 0;
        for (int i = 0; i < SYNTH_RATE * 0.05; i++) {
            double tt = (double)i / SYNTH_RATE;
            float n = rnd();
            float v = (n - prev) * 0.5f; prev = n;
            s[i0 + i] += amp * v * (float)exp(-tt / 0.012);
        }
    }
    // Bass note: low-passed saw, attack 10 ms (in the kick band clearly below the kick, as
    // in a real mix where the bass ducks under the kick)
    void bass(double ms, double lenMs, float freq, float amp) {
        ensure(ms + lenMs + 10);
        size_t i0 = idx(ms);
        int n = (int)(lenMs * SYNTH_RATE / 1000);
        float lp = 0, ph = 0;
        for (int i = 0; i < n; i++) {
            double tt = (double)i / SYNTH_RATE;
            ph += freq / SYNTH_RATE; if (ph >= 1) ph -= 1;
            float saw = 2 * ph - 1;
            lp += 0.03f * (saw - lp);
            float env = (float)fmin(1.0, tt / 0.01) * (float)fmin(1.0, (n - i) / (0.01 * SYNTH_RATE));
            s[i0 + i] += amp * lp * 1.5f * env;
        }
    }
    // Continuous sine (sub-bass / pad partial) with soft edges
    void tone(double ms, double lenMs, float freq, float amp, double attackMs = 30) {
        ensure(ms + lenMs + 10);
        size_t i0 = idx(ms);
        int n = (int)(lenMs * SYNTH_RATE / 1000);
        for (int i = 0; i < n; i++) {
            double tt = (double)i / SYNTH_RATE;
            float env = (float)fmin(1.0, tt * 1000 / attackMs) * (float)fmin(1.0, (n - i) / (0.03 * SYNTH_RATE));
            s[i0 + i] += amp * env * (float)sin(2 * M_PI * freq * tt);
        }
    }
    void pad(double ms, double lenMs, float amp) {
        tone(ms, lenMs, 220, amp, 800); tone(ms, lenMs, 261.6f, amp * 0.8f, 800);
        tone(ms, lenMs, 329.6f, amp * 0.7f, 800); tone(ms, lenMs, 440, amp * 0.4f, 800);
    }
    void tom(double ms, float amp) {
        ensure(ms + 250);
        size_t i0 = idx(ms);
        for (int i = 0; i < SYNTH_RATE * 0.2; i++) {
            double tt = (double)i / SYNTH_RATE;
            double f = 110 + 60 * exp(-tt / 0.05);
            s[i0 + i] += amp * (float)(sin(2 * M_PI * f * tt) * exp(-tt / 0.08));
        }
    }
    void crash(double ms, float amp) {
        ensure(ms + 1600);
        size_t i0 = idx(ms);
        float prev = 0;
        for (int i = 0; i < SYNTH_RATE * 1.5; i++) {
            double tt = (double)i / SYNTH_RATE;
            float n = rnd();
            s[i0 + i] += amp * (n - prev * 0.3f) * (float)exp(-tt / 0.5); prev = n;
        }
    }
    // Room noise over the whole length (always present, like a real microphone)
    void roomNoise(float amp) {
        for (auto &v : s) v += amp * rnd();
    }
    void beats(double fromMs, double toMs, double bpm) {
        double p = 60000.0 / bpm;
        for (double b = fromMs; b < toMs - 1; b += p) t.beatsMs.push_back(b);
    }
};

// ---------------- patterns ----------------
// One bar (4 beats) from ms; returns the end time
static double edmBar(Synth &y, double ms, double bpm, float level = 1.0f, bool kicks = true,
                     bool offBass = true, bool claps = true) {
    double p = 60000.0 / bpm;
    for (int b = 0; b < 4; b++) {
        double t0 = ms + b * p;
        if (kicks) y.kick(t0, 26000 * level);
        y.hat(t0 + p / 2, 5000 * level);
        y.hat(t0, 2500 * level);
        if (offBass) y.bass(t0 + p / 2, p * 0.4, b % 2 ? 55.0f : 49.0f, 9000 * level);
        if (claps && (b == 1 || b == 3)) y.snare(t0, 9000 * level);
    }
    return ms + 4 * p;
}

static double edmBars(Synth &y, double ms, double bpm, int bars, float level = 1.0f) {
    double start = ms;
    for (int i = 0; i < bars; i++) ms = edmBar(y, ms, bpm, level);
    y.beats(start, ms, bpm);
    return ms;
}

// Breakdown: pad (+ optional soft off-beat hats), beats run on (truth), no kicks
static double breakdown(Synth &y, double ms, double bpm, int bars, bool hats) {
    double p = 60000.0 / bpm, len = bars * 4 * p;
    y.pad(ms, len, 3500);
    if (hats) for (int b = 0; b < bars * 4; b++) y.hat(ms + b * p + p / 2, 1500);
    y.beats(ms, ms + len, bpm);
    y.t.breakMs.push_back(ms);
    y.t.breakMs.push_back(ms + len);
    return ms + len;
}

static Signal finish(Synth &y, double bpmEnd) {
    y.roomNoise(60);
    Signal sig;
    sig.samples = y.s;
    sig.truth = y.t;
    sig.truth.bpmEnd = bpmEnd;
    return sig;
}

// Dense song part (as dense_116, any tempo): kick 1+3 (+ "and" of 3 every other bar), snare
// 2+4, eighth hats, a sustained chord and random hats/snares/bass notes over it
static double denseBars(Synth &y, double ms, double bpm, int bars) {
    double p = 60000.0 / bpm, start = ms;
    for (int bar = 0; bar < bars; bar++) {
        y.kick(ms, 15000); y.kick(ms + 2 * p, 15000);
        if (bar % 2) y.kick(ms + 2.5 * p, 10000);
        y.snare(ms + p, 5000); y.snare(ms + 3 * p, 5000);
        for (int e = 0; e < 8; e++) y.hat(ms + e * p / 2, 1500);
        ms += 4 * p;
    }
    y.beats(start, ms, bpm);
    for (int h : {3, 4, 5}) y.tone(start, ms - start, 44100.0f / 512 * h * (bpm > 120 ? 1.26f : 1.0f), 2500, 800);
    for (double t = start; t < ms; t += 50 + 250 * (rnd() + 1) / 2) {
        float r = (rnd() + 1) / 2;
        if (r < 0.4f) y.hat(t, 3000 + 3000 * r);
        else if (r < 0.8f) y.snare(t, 9000 * r);
        else y.bass(t, 250, 110.0f + 40 * r, 5000);
    }
    return ms;
}

// Schlager / discofox bar: kick on 1+3 (or 4/4), snare 2+4, off-beat bass, eighth hats
static double schlagerBar(Synth &y, double ms, double bpm, float level, bool fourKick) {
    double p = 60000.0 / bpm;
    for (int b = 0; b < 4; b++) {
        double t0 = ms + b * p;
        if (fourKick || b % 2 == 0) y.kick(t0, 20000 * level);
        if (b % 2 == 1) y.snare(t0, 12000 * level);
        y.bass(t0 + p / 2, p * 0.35, b < 2 ? 73.4f : 65.4f, 8000 * level);
        y.hat(t0, 2500 * level); y.hat(t0 + p / 2, 3000 * level);
    }
    return ms + 4 * p;
}

Signal synthSilence(double seconds) {
    rngState = 999;
    Synth y;
    y.ensure(seconds * 1000);
    return finish(y, 0);
}

Signal synth(const char *name) {
    rngState = 12345;
    Synth y;
    std::string n = name;
    double ms = 0;
    if (n == "edm_128") {
        ms = edmBars(y, 0, 128, 32);
        return finish(y, 128);
    }
    if (n == "edm_124") {
        ms = edmBars(y, 0, 124, 32);
        return finish(y, 124);
    }
    if (n == "edm_sub_bass") {
        double p = 60000.0 / 128;
        ms = edmBars(y, 0, 128, 32);
        static const float notes[4] = {41.2f, 49.0f, 55.0f, 46.2f};
        for (int i = 0; i * 2 * p < ms; i++) y.tone(i * 2 * p, 2 * p, notes[i % 4], 9000, 15);
        return finish(y, 128);
    }
    if (n == "edm_breakdown_drop" || n == "edm_140") {
        double bpm = n == "edm_140" ? 140 : 128;
        ms = edmBars(y, 0, bpm, 16);
        ms = breakdown(y, ms, bpm, 8, true);
        y.t.dropsMs.push_back(ms);
        ms = edmBars(y, ms, bpm, 16);
        return finish(y, bpm);
    }
    if (n == "edm_long_breakdown") {
        ms = edmBars(y, 0, 128, 16);
        ms = breakdown(y, ms, 128, 14, false);   // ~26 s pad only
        y.t.dropsMs.push_back(ms);
        ms = edmBars(y, ms, 128, 16);
        return finish(y, 128);
    }
    if (n == "techno_double_break") {
        ms = edmBars(y, 0, 130, 16);
        ms = breakdown(y, ms, 130, 4, true);
        y.t.dropsMs.push_back(ms);          // first re-entry after the groove = the drop
        ms = edmBars(y, ms, 130, 1);
        ms = breakdown(y, ms, 130, 4, true);  // second break after one bar of kick → drop again
        y.t.dropsMs.push_back(ms);
        ms = edmBars(y, ms, 130, 16);
        return finish(y, 130);
    }
    if (n == "schlager_kick_13") {
        double start = 0;
        for (int i = 0; i < 32; i++) ms = schlagerBar(y, ms, 130, 1.0f, false);
        y.beats(start, ms, 130);
        return finish(y, 130);
    }
    if (n == "schlager_refrain") {
        double p = 60000.0 / 130;
        for (int i = 0; i < 16; i++) ms = schlagerBar(y, ms, 130, 0.4f, false);
        // "Stop" bar: only a held chord, no drums (the classic break before the refrain)
        y.pad(ms, 4 * p, 3000);
        ms += 4 * p;
        y.crash(ms, 6000);
        for (int i = 0; i < 16; i++) ms = schlagerBar(y, ms, 130, 1.2f, true);
        y.beats(0, ms, 130);
        return finish(y, 130);
    }
    if (n == "pop_90_gaps") {
        double p = 60000.0 / 90;
        static const std::vector<std::vector<double>> kicks = {{0, 2.5}, {0, 1.5, 2}, {0, 2}, {0.5, 2.5, 3.5}};
        for (int bar = 0; bar < 24; bar++) {
            for (double k : kicks[bar % 4]) y.kick(ms + k * p, 22000);
            y.snare(ms + p, 14000); y.snare(ms + 3 * p, 14000);
            for (int e = 0; e < 8; e++) y.hat(ms + e * p / 2, e % 2 ? 2000 : 3500);
            ms += 4 * p;
        }
        y.beats(0, ms, 90);
        return finish(y, 90);
    }
    if (n == "rock_fill") {
        double p = 60000.0 / 120;
        for (int bar = 0; bar < 32; bar++) {
            bool fill = bar % 8 == 7;
            if (bar % 8 == 0 && bar) y.crash(ms, 7000);
            y.kick(ms, 22000);
            if (!fill) { y.kick(ms + 2 * p, 22000); y.kick(ms + 2.5 * p, 18000); }
            y.snare(ms + p, 15000);
            if (!fill) y.snare(ms + 3 * p, 15000);
            else for (int s16 = 8; s16 < 16; s16++) y.tom(ms + s16 * p / 4, 12000);
            for (int e = 0; e < 8; e++) y.hat(ms + e * p / 2, 3000);
            y.bass(ms, p * 1.8, 82.4f, 7000); y.bass(ms + 2 * p, p * 1.8, 73.4f, 7000);
            ms += 4 * p;
        }
        y.beats(0, ms, 120);
        return finish(y, 120);
    }
    if (n == "tempo_change") {
        ms = edmBars(y, 0, 120, 15);
        ms = edmBars(y, ms, 128, 16);
        return finish(y, 128);
    }
    if (n == "rhythm_lost") {   // schlager (kick on 1+3), then music without a steady rhythm
        for (int i = 0; i < 16; i++) ms = schlagerBar(y, ms, 130, 1.0f, false);
        y.beats(0, ms, 130);
        y.t.breakMs.push_back(ms);
        double end = ms + 30000, t = ms;
        // held chord on multiples of the step rate (86.13 Hz): a pure sine off that grid
        // ripples with the step phase (a synthetic artefact real instruments don't have)
        for (int h : {3, 4, 5}) y.tone(ms, 30000, 44100.0f / 512 * h, 2500, 800);
        while (t < end) {
            float r = (rnd() + 1) / 2;   // 0 … 1
            if (r < 0.5f) y.hat(t, 3000 + 2000 * r);
            else y.snare(t, 2500 * r);
            if (r > 0.8f) y.bass(t, 300, 55.0f, 5000);
            t += 60 + 340 * (rnd() + 1) / 2;   // dense, irregular notes (~5 per second, as measured)
        }
        ms = end;
        return finish(y, 0);
    }
    // Real song (2026-12-20 log): steady 116 BPM, kick on 1+3, but dense irregular material
    // on top (vocals, guitar, fills) – the tempo estimate stays put at 116 while its
    // confidence only reaches 0.1–0.2. The clock must run anyway.
    // Hard cut from one dense song to the next at a different tempo (DJ skipping a track)
    if (n == "switch_94_140" || n == "switch_140_94") {
        bool up = n == "switch_94_140";
        double a = up ? 94 : 140, bb = up ? 140 : 94;
        ms = denseBars(y, 0, a, up ? 12 : 18);
        y.t.breakMs.push_back(ms);
        y.t.breakMs.push_back(ms);
        ms = denseBars(y, ms, bb, up ? 24 : 16);
        return finish(y, bb);
    }
    if (n == "dense_116") {
        double p = 60000.0 / 116;
        for (int bar = 0; bar < 40; bar++) {
            y.kick(ms, 15000); y.kick(ms + 2 * p, 15000);
            if (bar % 2) y.kick(ms + 2.5 * p, 10000);
            y.snare(ms + p, 5000); y.snare(ms + 3 * p, 5000);
            for (int e = 0; e < 8; e++) y.hat(ms + e * p / 2, 1500);
            ms += 4 * p;
        }
        y.beats(0, ms, 116);
        for (int h : {3, 4, 5}) y.tone(0, ms, 44100.0f / 512 * h, 2500, 800);
        for (double t = 0; t < ms; t += 50 + 250 * (rnd() + 1) / 2) {
            float r = (rnd() + 1) / 2;
            if (r < 0.4f) y.hat(t, 3000 + 3000 * r);
            else if (r < 0.8f) y.snare(t, 9000 * r);
            else y.bass(t, 250, 110.0f + 40 * r, 5000);
        }
        return finish(y, 116);
    }
    // Same, but the kick plays a syncopated pattern off the plain beat grid (measured in the
    // real song: intervals 1034 / 1207 / 615 / 952 / 174 ms … repeating per bar pair)
    if (n == "dense_116_synco") {
        double p = 60000.0 / 116;
        static const double kicks[] = {0, 2, 4.33, 5.52, 7.36};   // beats within 8 (two bars)
        for (int bar = 0; bar < 40; bar += 2) {
            for (double k : kicks) y.kick(ms + k * p, 15000);
            for (int b = 1; b < 8; b += 2) y.snare(ms + b * p, 5000);
            for (int e = 0; e < 16; e++) y.hat(ms + e * p / 2, 1500);
            ms += 8 * p;
        }
        y.beats(0, ms, 116);
        for (int h : {3, 4, 5}) y.tone(0, ms, 44100.0f / 512 * h, 2500, 800);
        for (double t = 0; t < ms; t += 50 + 250 * (rnd() + 1) / 2) {
            float r = (rnd() + 1) / 2;
            if (r < 0.4f) y.hat(t, 3000 + 3000 * r);
            else if (r < 0.8f) y.snare(t, 9000 * r);
            else y.bass(t, 250, 110.0f + 40 * r, 5000);
        }
        return finish(y, 116);
    }
    if (n == "drop_faster") {   // after the breakdown the drop runs 1.5 % faster (clock tempo off)
        ms = edmBars(y, 0, 134, 16);
        ms = breakdown(y, ms, 134, 8, true);
        y.t.dropsMs.push_back(ms);
        // bass hits half a beat early (a real track: the detector counts some as kicks) and a
        // loud off-beat stab: the onset peaks don't sit on the kicks
        double p = 60000.0 / 136;
        for (int i = 0; i < 32 * 4; i++) {
            if (i % 2) y.kick(ms + i * p - p / 2, 26000 * 0.8f);
            y.snare(ms + i * p + p * 0.3, 14000);
        }
        ms = edmBars(y, ms, 136, 32);
        return finish(y, 136);
    }
    if (n == "start_from_silence") {
        y.ensure(5000);
        ms = edmBars(y, 5000, 128, 16);
        return finish(y, 128);
    }
    if (n == "music_stops") {
        ms = edmBars(y, 0, 128, 16);
        y.t.silenceFromMs = ms;
        y.ensure(ms + 10000);
        return finish(y, 0);
    }
    if (n == "noise_only") {
        y.ensure(20000);
        for (auto &v : y.s) v += 3000 * rnd();
        return finish(y, 0);
    }
    // --- from the final review: cases real music has ---
    if (n == "edm_loud_offbass") {   // off-beat bass louder than the kick (real EDM): beat = kick
        double p = 60000.0 / 128;
        for (int bar = 0; bar < 32; bar++) {
            for (int b = 0; b < 4; b++) {
                y.bass(ms + b * p + p / 2, p * 0.4, 49.0f, 27000);
                y.hat(ms + b * p + p / 2, 6000);   // open hat on the off-beat as well
            }
            ms = edmBar(y, ms, 128);
        }
        y.beats(0, ms, 128);
        return finish(y, 128);
    }
    // Breakdown with soft kicks in its second half, drop kicks a bit weaker than the groove
    // (like the real track: soft kicks ~25 %, drop kicks ~65 % of the groove kicks)
    if (n == "edm_soft_break") {
        double p = 60000.0 / 128;
        ms = edmBars(y, 0, 128, 16);
        double b0 = ms;
        ms = breakdown(y, ms, 128, 8, true);
        for (int i = 16; i < 32; i++) y.kick(b0 + i * p, 26000 * 0.25f);
        y.t.dropsMs.push_back(ms);
        double d0 = ms;
        ms = edmBars(y, ms, 128, 16);   // kick back at full strength (soft kicks used no chance)
        y.beats(d0, d0 + 4 * p, 128);
        return finish(y, 128);
    }
    if (n == "brown_noise") {   // low rumble (traffic, fan, bass from next door) without music
        y.ensure(20000);
        float b = 0;
        for (auto &v : y.s) { b = b * 0.995f + rnd() * 400; v += b; }
        return finish(y, 0);
    }
    if (n == "discofox_stop") {   // discofox: kick 4/4, one stop bar before the refrain → no drop
        double p = 60000.0 / 128;
        for (int i = 0; i < 16; i++) ms = schlagerBar(y, ms, 128, 0.6f, true);
        y.t.breakMs.push_back(ms); y.t.breakMs.push_back(ms + 4 * p);   // the stop bar
        y.pad(ms, 4 * p, 3000); ms += 4 * p; y.crash(ms, 6000);
        for (int i = 0; i < 16; i++) ms = schlagerBar(y, ms, 128, 1.2f, true);
        y.beats(0, ms, 128);
        return finish(y, 128);
    }
    if (n == "pop4_fill") {   // pop 4/4, a bar of snare/tom fill without kick every 8 bars → no drop
        double p = 60000.0 / 124;
        for (int bar = 0; bar < 32; bar++) {
            if (bar % 8 == 7) {
                for (int s16 = 0; s16 < 16; s16++) {
                    if (s16 % 2) y.tom(ms + s16 * p / 4, 12000); else y.snare(ms + s16 * p / 4, 10000);
                }
                ms += 4 * p;
            } else ms = edmBar(y, ms, 124);
        }
        y.beats(0, ms, 124);
        return finish(y, 124);
    }
    // Next song at the same tempo, phase shifted by half a beat: after a 1.5 s pause or gapless
    if (n == "song_gap_128_50" || n == "song_crossfade_128_50") {
        ms = edmBars(y, 0, 128, 16);
        y.t.breakMs.push_back(ms);   // [end of song A, start of song B]
        ms += (n == "song_gap_128_50" ? 1500 : 0) + 0.5 * 60000.0 / 128;
        y.t.breakMs.push_back(ms);
        y.ensure(ms);
        ms = edmBars(y, ms, 128, 24);
        return finish(y, 128);
    }
    if (n == "volume_50") {   // the music gets 6 dB quieter (DJ turns down) → kicks still detected
        ms = edmBars(y, 0, 128, 16);
        y.t.breakMs.push_back(ms);
        ms = edmBars(y, ms, 128, 24, 0.5f);
        return finish(y, 128);
    }
    if (n == "rolling_bass_break") {   // breakdown with a rolling 16th bass → clock keeps its tempo
        double p = 60000.0 / 128;
        ms = edmBars(y, 0, 128, 16);
        for (int i = 0; i < 32 * 4; i++) if (i % 4) y.bass(ms + i * p / 4, p * 0.2, 49.0f, 12000);
        ms = breakdown(y, ms, 128, 8, true);
        y.t.dropsMs.push_back(ms);
        ms = edmBars(y, ms, 128, 16);
        return finish(y, 128);
    }
    // Build-up with the kick running on: rising 16th hats and a snare roll over 8 bars, then
    // the drop (crash, bass). _gap: full kick, silent for the last 2 beats; else a filtered
    // (quieter) kick throughout
    if (n == "edm_hat_buildup" || n == "edm_hat_buildup_gap") {
        bool gap = n == "edm_hat_buildup_gap";
        double p = 60000.0 / 128;
        ms = edmBars(y, 0, 128, 16);
        double start = ms;
        for (int i = 0; i < 8 * 16; i++) {
            double f = i / 128.0, t0 = ms + i * p / 4;
            if (i % 4 == 0 && !(gap && i >= 8 * 16 - 8)) y.kick(t0, gap ? 22000 : 15000);
            y.hat(t0, 1500 + 14000 * f * f);
            if (i % (f < 0.5 ? 4 : f < 0.75 ? 2 : 1) == 0) y.snare(t0, 2000 + 6000 * f);
        }
        ms += 8 * 4 * p;
        y.beats(start, ms, 128);
        y.t.dropsMs.push_back(ms);
        y.crash(ms, 8000);
        ms = edmBars(y, ms, 128, 16);
        return finish(y, 128);
    }
    if (n == "hats_rise_no_drop") {   // the hats get louder over 8 bars and stay: no drop
        double p = 60000.0 / 128;
        ms = edmBars(y, 0, 128, 16);
        double start = ms;
        for (int bar = 0; bar < 24; bar++) {
            double f = bar < 8 ? bar / 8.0 : 1.0;
            for (int b = 0; b < 4; b++) {
                double t0 = ms + b * p;
                y.kick(t0, 26000);
                y.bass(t0 + p / 2, p * 0.4, b % 2 ? 55.0f : 49.0f, 9000);
                if (b == 1 || b == 3) y.snare(t0, 9000);
                for (int k = 0; k < 4; k++) y.hat(t0 + k * p / 4, 1500 + 9000 * f);
            }
            ms += 4 * p;
        }
        y.beats(start, ms, 128);
        return finish(y, 128);
    }
    return Signal();
}

const std::vector<const char *> &synthNames() {
    static const std::vector<const char *> names = {
        "edm_128", "edm_124", "edm_140", "edm_sub_bass", "edm_breakdown_drop", "edm_long_breakdown",
        "techno_double_break", "schlager_kick_13", "schlager_refrain", "pop_90_gaps", "rock_fill",
        "tempo_change", "start_from_silence", "music_stops", "noise_only", "discofox_stop", "pop4_fill",
        "song_gap_128_50", "song_crossfade_128_50", "volume_50", "rolling_bass_break", "brown_noise", "edm_loud_offbass", "edm_soft_break", "drop_faster", "rhythm_lost", "dense_116", "dense_116_synco", "edm_hat_buildup", "edm_hat_buildup_gap", "hats_rise_no_drop", "switch_94_140", "switch_140_94"};
    return names;
}
