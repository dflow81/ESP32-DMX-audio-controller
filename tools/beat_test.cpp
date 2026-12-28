// PC tests for the audio analysis (FFT, onset, kick, tempo, beat clock, drops).
// Build + run (all scenarios, or name some):
//   g++ -std=gnu++11 -O2 -Wall -Iinclude -Itools tools/beat_test.cpp tools/beat_synth.cpp
//       tools/host_fft.cpp src/beat.cpp src/btrack.cpp -o beat_test && ./beat_test [name …]
#include <math.h>
#include <algorithm>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "fft_mag.h"
#include "beat.h"
#include "beat_synth.h"
#include "audio_load.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("  FAIL %s:%d  %s  ", __FILE__, __LINE__, #c); \
                           printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

// ---------------- FFT ----------------
static void fft_sine() {
    fftMagInit();
    static float mag[FFT_N / 2];
    float *in = fftInput();
    const double A = 10000, f = 44100.0 * 10 / FFT_N;   // exactly bin 10
    double wsum = 0;
    for (int i = 0; i < FFT_N; i++) {
        in[i] = (float)(A * sin(2 * M_PI * f * i / 44100.0));
        wsum += 0.54 - 0.46 * cos(2 * M_PI * i / (FFT_N - 1));
    }
    fftMagnitude(mag);
    double expect = A * wsum / 2;
    CHECK(fabs(mag[10] - expect) < expect * 0.02, "mag10=%.0f expect=%.0f", mag[10], expect);
    CHECK(mag[9] < expect * 0.5 && mag[11] < expect * 0.5, "neighbours %.0f %.0f", mag[9], mag[11]);
    CHECK(mag[100] < expect * 0.01, "bin100=%.0f", mag[100]);
    CHECK(mag[0] < expect * 0.01, "dc=%.0f", mag[0]);
}

// ---------------- /api/load: audio share of one analysis step ----------------
// One step = FFT_HOP samples (not the 1024-sample window): 512 / 44100 Hz = 11.61 ms
static void audio_load() {
    CHECK(audioStepUs(44100.0f) == 11610, "step %u us", (unsigned)audioStepUs(44100.0f));
    CHECK(audioStepUs(48000.0f) == 10667, "step 48k %u us", (unsigned)audioStepUs(48000.0f));
    CHECK(audioStepUs(0) == 0, "no rate");
    CHECK(audioLoadPercent(3647, audioStepUs(44100.0f)) == 31, "3647 us → %d %%", audioLoadPercent(3647, audioStepUs(44100.0f)));
    CHECK(audioLoadPercent(11610, 11610) == 100, "full step");
    CHECK(audioLoadPercent(5000, 0) == 0, "no step → 0");
    printf("  step %u us at 44.1 kHz, 3647 us = %d %%\n", (unsigned)audioStepUs(44100.0f),
           audioLoadPercent(3647, audioStepUs(44100.0f)));
}

// ---------------- analysis like on the device ----------------
struct Ev { double ms; float strength; float bpm; bool sure; };
struct Run {
    std::vector<Ev> kicks, beats, drops;
    std::vector<Ev> steps;   // every step: bpm / strength (for tempo checks)
};

struct Gates { double k = 0, s = 0, h = 0; };

static void bands(const float *mag, double &k, double &s, double &h) {
    k = s = h = 0;
    for (int i = 1; i <= 2; i++) k += mag[i];
    for (int i = 7; i <= 15; i++) s += mag[i];
    for (int i = 180; i <= 450; i++) h += mag[i];
}

// Feeds the signal step by step; f(mag, nowMs, k, s, h) per step
template <class F> static void steps(const Signal &sig, F f) {
    static float mag[FFT_N / 2];
    fftMagInit();
    for (size_t end = FFT_N; end <= sig.samples.size(); end += FFT_HOP) {
        float *in = fftInput();
        double dc = 0;
        for (int i = 0; i < FFT_N; i++) { in[i] = sig.samples[end - FFT_N + i]; dc += in[i]; }
        dc /= FFT_N;
        for (int i = 0; i < FFT_N; i++) in[i] -= (float)dc;
        fftMagnitude(mag);
        double k, s, h;
        bands(mag, k, s, h);
        f(mag, (uint32_t)(end * 1000.0 / SYNTH_RATE), k, s, h);
    }
}

// Noise gates like the calibration "silence" on the device: peak × 1.3
static Gates calibrate() {
    static Gates g;
    static bool done = false;
    if (done) return g;
    Signal sil = synthSilence(3);
    steps(sil, [&](const float *, uint32_t, double k, double s, double h) {
        g.k = fmax(g.k, k); g.s = fmax(g.s, s); g.h = fmax(g.h, h);
    });
    g.k *= 1.3; g.s *= 1.3; g.h *= 1.3;
    done = true;
    return g;
}

// timeOffset: the device clock at the start (millis() wraps after 49.7 days)
static Run analyse(const Signal &sig, uint32_t timeOffset = 0) {
    Gates g = calibrate();
    BeatTracker bt;
    Run r;
    steps(sig, [&](const float *mag, uint32_t now, double k, double s, double h) {
        BeatInput in;
        in.mag = mag; in.nowMs = now + timeOffset;
        in.kickRaw = k; in.snareRaw = s; in.hihatRaw = h;
        in.kickGate = g.k; in.snareGate = g.s; in.hihatGate = g.h;
        BeatOutput o = bt.process(in);
        if (o.kick) r.kicks.push_back({(double)now, o.strength, o.bpm, o.tempoSure});
        if (o.beat) r.beats.push_back({(double)(uint32_t)(o.beatMs - timeOffset), o.strength, o.bpm, o.tempoSure});
        if (o.drop) r.drops.push_back({(double)now, o.strength, o.bpm, o.tempoSure});
        r.steps.push_back({(double)now, o.strength, o.bpm, o.tempoSure});
    });
    return r;
}

// Matches events (time + shift) to truth within ±tol; counts from fromMs on
struct Match { int hit = 0, miss = 0, extra = 0; double meanErr = 0;
               double recall() const { return hit + miss ? (double)hit / (hit + miss) : 1; }
               double precision() const { return hit + extra ? (double)hit / (hit + extra) : 1; } };

static Match match(const std::vector<Ev> &ev, const std::vector<double> &truth, double shift,
                   double tol, double fromMs, double toMs = 1e12, std::vector<double> *absErr = nullptr) {
    Match m;
    std::vector<bool> used(truth.size(), false);
    double errSum = 0;
    for (auto &e : ev) {
        double t = e.ms + shift;
        if (t < fromMs || t > toMs) continue;
        int best = -1; double bd = tol;
        for (size_t i = 0; i < truth.size(); i++)
            if (!used[i] && fabs(truth[i] - t) <= bd) { bd = fabs(truth[i] - t); best = (int)i; }
        if (best >= 0) {
            used[best] = true; m.hit++; errSum += t - truth[best];
            if (absErr) absErr->push_back(fabs(t - truth[best]));
        }
        else m.extra++;
    }
    for (size_t i = 0; i < truth.size(); i++)
        if (!used[i] && truth[i] >= fromMs && truth[i] <= toMs) m.miss++;
    m.meanErr = m.hit ? errSum / m.hit : 0;
    return m;
}

#define KICK_SHIFT (-20.0)   // kicks are reported ~1–2 steps after the attack

// ---------------- Task 2: kicks ----------------
static void kick_recall() {
    for (const char *n : {"edm_128", "edm_sub_bass", "schlager_kick_13"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        Match m = match(r.kicks, sig.truth.kicksMs, KICK_SHIFT, 50, 1000);
        printf("  %-20s kicks recall %.3f precision %.3f (hit %d miss %d extra %d)\n", n,
               m.recall(), m.precision(), m.hit, m.miss, m.extra);
        CHECK(m.recall() >= 0.97, "%s", n);
        CHECK(m.precision() >= 0.95, "%s", n);
    }
    Run r = analyse(synth("noise_only"));
    printf("  %-20s kicks %d\n", "noise_only", (int)r.kicks.size());
    CHECK(r.kicks.size() <= 2, "noise kicks %d", (int)r.kicks.size());
}

// ---------------- Task 3: tempo + beat clock ----------------
static double musicStart(const Signal &sig) { return sig.truth.beatsMs.empty() ? 0 : sig.truth.beatsMs[0]; }

static Match beatMatch(const Signal &sig, const Run &r, double fromMs = -1) {
    if (fromMs < 0) fromMs = musicStart(sig) + 4000;   // settling time
    double to = sig.truth.silenceFromMs >= 0 ? sig.truth.silenceFromMs : 1e12;
    return match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, fromMs, to);
}

static float bpmAtEnd(const Run &r) { return r.steps.empty() ? 0 : r.steps.back().bpm; }

// ---------------- timing figures (report only – the pass limits stay those of the tests) ----------------
// Phase: an output beat is meant for beatMs + BEAT_LEAD_MS (it is sent that much early),
// so it is compared there with the reference beat, within ±50 ms like everywhere here.
#define LOCK_BEATS 8   // "settled": this many reference beats in a row hit

static double percentile(std::vector<double> v, double p) {   // nearest rank
    if (v.empty()) return NAN;
    std::sort(v.begin(), v.end());
    size_t k = (size_t)ceil(p * v.size());
    return v[k ? k - 1 : 0];
}

// Time from startMs until the clock hits LOCK_BEATS reference beats in a row (measured to
// the first beat of that run); −1 = never
static double settleMs(const Signal &sig, const Run &r, double startMs, double toMs = 1e12) {
    const std::vector<double> &tr = sig.truth.beatsMs;
    int run = 0;
    for (size_t i = 0; i < tr.size(); i++) {
        if (tr[i] < startMs || tr[i] > toMs) continue;
        bool hit = false;
        for (auto &e : r.beats) if (fabs(e.ms + BEAT_LEAD_MS - tr[i]) <= 50) { hit = true; break; }
        run = hit ? run + 1 : 0;
        if (run == LOCK_BEATS) return tr[i - (LOCK_BEATS - 1)] - startMs;
    }
    return -1;
}

// Time after fromMs from which the shown tempo stays right (sure, ±2 BPM); −1 = never
static double tempoSettleMs(const Run &r, double fromMs, double wantBpm) {
    double settled = -1;
    for (auto &st : r.steps)
        if (st.ms > fromMs) {
            bool ok = st.sure && fabs(st.bpm - wantBpm) <= 2;
            if (!ok) settled = -1; else if (settled < 0) settled = st.ms;
        }
    return settled < 0 ? -1 : settled - fromMs;
}

struct Timing { double settle = -1, median = NAN, p95 = NAN; int hit = 0, miss = 0, extra = 0; };

// Phase figures from the settled point on (else from music start + 4 s) up to silence/end
static Timing timing(const Signal &sig, const Run &r) {
    Timing t;
    double start = sig.truth.beatsMs.empty() ? 0 : sig.truth.beatsMs[0];
    double to = sig.truth.silenceFromMs >= 0 ? sig.truth.silenceFromMs : 1e12;
    t.settle = settleMs(sig, r, start, to);
    double from = start + (t.settle >= 0 ? t.settle : 4000);
    std::vector<double> err;
    Match m = match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, from, to, &err);
    t.median = percentile(err, 0.5);
    t.p95 = percentile(err, 0.95);
    t.hit = m.hit; t.miss = m.miss; t.extra = m.extra;
    return t;
}

static void printTiming(const char *n, const Timing &t) {
    char settle[16];
    if (t.settle >= 0) snprintf(settle, sizeof settle, "%5.1f s", t.settle / 1000);
    else snprintf(settle, sizeof settle, "  never");
    printf("  %-22s settle %s  |err| median %4.1f ms p95 %4.1f ms  hit %3d miss %2d extra %2d\n",
           n, settle, t.median, t.p95, t.hit, t.miss, t.extra);
}

static void checkBeats(const char *n, double minRecall, double minPrec, double bpm, double bpmTol) {
    Signal sig = synth(n);
    Run r = analyse(sig);
    Match m = beatMatch(sig, r);
    float b = bpmAtEnd(r);
    printf("  %-20s beats recall %.3f precision %.3f (miss %d extra %d) bpm %.1f err %+.0f ms\n", n,
           m.recall(), m.precision(), m.miss, m.extra, b, m.meanErr);
    CHECK(m.recall() >= minRecall, "%s recall", n);
    CHECK(m.precision() >= minPrec, "%s precision", n);
    if (bpm > 0) CHECK(fabs(b - bpm) <= bpmTol, "%s bpm %.1f", n, b);
}

static void beats_edm() {
    checkBeats("edm_128", 0.97, 0.97, 128, 1);
    checkBeats("edm_sub_bass", 0.97, 0.97, 128, 1);
    checkBeats("edm_140", 0.97, 0.97, 140, 1);
    checkBeats("edm_124", 0.97, 0.97, 124, 1);
}

static void beats_schlager_pop() {
    checkBeats("schlager_kick_13", 0.95, 0.95, 130, 2);
    checkBeats("schlager_refrain", 0.95, 0.95, 130, 2);
    checkBeats("pop_90_gaps", 0.90, 0.90, 90, 2);
    checkBeats("rock_fill", 0.90, 0.90, 120, 2);
}

static void beats_breakdown() {
    for (const char *n : {"edm_breakdown_drop", "edm_long_breakdown"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        double b0 = sig.truth.breakMs[0], b1 = sig.truth.breakMs[1];
        Match m = match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, b0, b1);
        double p = 60000.0 / sig.truth.bpmEnd;
        double sIn = 0, sAfter = 0; int nIn = 0, nAfter = 0;
        for (auto &e : r.beats) {
            double t = e.ms + BEAT_LEAD_MS;
            if (t > b0 + 4 * p && t < b1) { sIn += e.strength; nIn++; }
            if (t > b1 + 2 * p && t < b1 + 10 * p) { sAfter += e.strength; nAfter++; }
        }
        sIn = nIn ? sIn / nIn : 1; sAfter = nAfter ? sAfter / nAfter : 0;
        printf("  %-20s breakdown recall %.3f (miss %d)  strength in %.2f after %.2f\n", n, m.recall(), m.miss, sIn, sAfter);
        CHECK(m.recall() >= 0.95, "%s breakdown recall", n);
        CHECK(sIn < 0.5, "%s strength in breakdown %.2f", n, sIn);
        CHECK(sAfter > 0.8, "%s strength after drop %.2f", n, sAfter);
        Match all = beatMatch(sig, r);
        CHECK(all.recall() >= 0.95 && all.precision() >= 0.95, "%s overall %.3f/%.3f", n, all.recall(), all.precision());
    }
}

static void tempo_change() {
    Signal sig = synth("tempo_change");
    Run r = analyse(sig);
    double change = 15 * 4 * 500.0;   // 15 bars at 120
    bool ok = true; float worst = 128;
    for (auto &st : r.steps) if (st.ms > change + 4000 && fabs(st.bpm - 128) > 1) { ok = false; worst = st.bpm; }
    Match m = beatMatch(sig, r);
    printf("  tempo_change         recall %.3f precision %.3f, after change bpm ok %d (%.1f)\n", m.recall(), m.precision(), ok, worst);
    CHECK(ok, "bpm after change %.1f", worst);
    CHECK(m.recall() >= 0.9, "recall");
}

// The drop comes back at a slightly different tempo (clock ran free through the breakdown):
// the kicks pull the clock's tempo over, it must not keep slipping off them
static void drop_tempo() {
    Signal sig = synth("drop_faster");
    Run r = analyse(sig);
    double d = sig.truth.dropsMs[0];
    Match m = match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, d + 6000);
    float bpm = r.steps.empty() ? 0 : r.steps.back().bpm, worst = 136;
    for (auto &st : r.steps) if (st.ms > d + 5000 && fabs(st.bpm - 136) > fabs(worst - 136)) worst = st.bpm;
    printf("  drop_faster          after drop recall %.3f precision %.3f bpm %.1f, from drop+5 s worst %.1f\n",
           m.recall(), m.precision(), bpm, worst);
    CHECK(fabs(worst - 136) <= 0.5, "bpm 5 s after drop %.1f", worst);
    CHECK(m.recall() >= 0.95 && m.precision() >= 0.95, "after drop %.3f/%.3f", m.recall(), m.precision());
    CHECK(fabs(bpm - 136) <= 0.5, "bpm %.1f", bpm);
}

// No steady rhythm any more (rubato, a waltz without drums): the clock stops instead of
// running on at a wrong tempo
static void rhythm_lost() {
    Signal sig = synth("rhythm_lost");
    Run r = analyse(sig);
    double end = sig.truth.breakMs[0];
    int late = 0;
    for (auto &e : r.beats) if (e.ms > end + 15000) late++;   // estimate window ~6 s + 8 s
    Match m = match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, 4000, end);
    printf("  rhythm_lost          before recall %.3f, beats from 15 s after the rhythm %d\n", m.recall(), late);
    CHECK(m.recall() >= 0.95, "before %.3f", m.recall());
    CHECK(late <= 3, "beats without rhythm %d", late);
}

// Steady tempo under dense irregular material: low confidence, but the estimate stays put –
// the clock must start within a few seconds and keep running (real song, 2026-12-20)
static void dense_steady() {
    for (const char *n : {"dense_116", "dense_116_synco"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        Match m = beatMatch(sig, r, 8000);
        float b = bpmAtEnd(r);
        printf("  %-20s from 8 s recall %.3f precision %.3f bpm %.1f\n", n, m.recall(), m.precision(), b);
        CHECK(m.recall() >= 0.9, "%s recall from 8 s %.3f", n, m.recall());
        CHECK(m.precision() >= 0.9, "%s precision from 8 s %.3f", n, m.precision());
        CHECK(fabs(b - 116) <= 2, "%s bpm %.1f", n, b);
    }
}

static void start_from_silence() {
    Signal sig = synth("start_from_silence");
    Run r = analyse(sig);
    double firstKick = sig.truth.kicksMs[0];
    double firstBeat = r.beats.empty() ? 1e9 : r.beats[0].ms;
    double minGap = 1e9;
    for (size_t i = 1; i < r.beats.size(); i++) minGap = fmin(minGap, r.beats[i].ms - r.beats[i - 1].ms);
    printf("  start_from_silence   first beat %+.0f ms after first kick, min gap %.0f ms\n", firstBeat - firstKick, minGap);
    CHECK(firstBeat <= firstKick + 50, "first beat %.0f kick %.0f", firstBeat, firstKick);
    CHECK(minGap >= 200, "double beat %.0f", minGap);
    Match m = beatMatch(sig, r, firstKick);
    printf("  start_from_silence   recall from first kick %.3f precision %.3f\n", m.recall(), m.precision());
    CHECK(m.recall() >= 0.95 && m.precision() >= 0.95, "from start");
}

static void music_stops() {
    Signal sig = synth("music_stops");
    Run r = analyse(sig);
    double stop = sig.truth.silenceFromMs;
    bool bpmZero = true; int late = 0;
    for (auto &st : r.steps) if (st.ms > stop + 5000 && st.bpm != 0) bpmZero = false;
    for (auto &e : r.beats) if (e.ms > stop + 5000) late++;
    printf("  music_stops          bpm 0 after 5 s: %d, beats after: %d\n", bpmZero, late);
    CHECK(bpmZero, "bpm not 0");
    CHECK(late == 0, "beats after stop %d", late);
}

static void noise_beats() {
    Run r = analyse(synth("noise_only"));
    bool sure = false;
    for (auto &st : r.steps) sure |= st.sure;
    printf("  noise_only           beats %d sure %d\n", (int)r.beats.size(), sure);
    CHECK(r.beats.size() <= 2, "beats %d", (int)r.beats.size());
    CHECK(!sure, "tempo sure on noise");
    // Low rumble above the gate (gate measured in a quiet room): a few kicks may slip through,
    // but no running beat and no tempo display
    r = analyse(synth("brown_noise"));
    int bpmSteps = 0;   // a chance run of 4 precise intervals may show a tempo briefly
    for (auto &st : r.steps) bpmSteps += st.bpm > 0;
    printf("  brown_noise          kicks %d beats %d tempo shown %.1f s\n", (int)r.kicks.size(), (int)r.beats.size(), bpmSteps * 0.01161);
    CHECK(r.beats.size() <= 5, "rumble beats %d", (int)r.beats.size());
    CHECK(bpmSteps * 0.01161 <= 1.0, "rumble tempo shown %.1f s", bpmSteps * 0.01161);
}

static void latency() {
    Signal sig = synth("edm_128");
    Run r = analyse(sig);
    Match m = match(r.beats, sig.truth.beatsMs, 0, 100, 4000);
    printf("  latency              mean beat − truth %+.1f ms (hit %d)\n", m.meanErr, m.hit);
    CHECK(fabs(m.meanErr + BEAT_LEAD_MS) <= 15, "mean err %.1f", m.meanErr);
}

// Diagnosis (not a test): kick-band energy around the first kicks of a scenario
static void debug_kicks() {
    const char *n = getenv("SCEN") ? getenv("SCEN") : "edm_128";
    Signal sig = synth(n);
    Run r = analyse(sig);
    for (size_t i = 0; i < r.kicks.size() && i < 16; i++) {
        double best = 1e9;
        for (double t : sig.truth.kicksMs) if (fabs(r.kicks[i].ms - t) < fabs(best)) best = r.kicks[i].ms - t;
        printf("  kick %.0f  nearest truth %+.0f\n", r.kicks[i].ms, best);
    }
    int c = 0;
    steps(sig, [&](const float *, uint32_t now, double k, double s, double) {
        if (now > 1800 && now < 2800 && c++ < 90) printf("  %u k=%.0f s=%.0f\n", now, k, s);
    });
}

// ---------------- Task 4: drops ----------------
static void drops() {
    // Drop logic as before the library switch (groove of 8 kicks, 1.5–30 s without kick, strong
    // kick among the first 4). Not covered: a rolling bass through the breakdown counts as kicks
    // and hides the break (rolling_bass_break gets no drop).
    for (const char *n : {"edm_breakdown_drop", "edm_long_breakdown", "edm_140", "techno_double_break",
                          "edm_soft_break", "edm_hat_buildup", "edm_hat_buildup_gap"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        const std::vector<double> &want = sig.truth.dropsMs;
        printf("  %-20s drops %d", n, (int)r.drops.size());
        for (size_t i = 0; i < r.drops.size(); i++)
            printf("  at %.0f (want %.0f)", r.drops[i].ms, i < want.size() ? want[i] : -1.0);
        printf("\n");
        CHECK(r.drops.size() == want.size(), "%s drops %d want %d", n, (int)r.drops.size(), (int)want.size());
        for (size_t i = 0; i < r.drops.size() && i < want.size(); i++)
            CHECK(fabs(r.drops[i].ms - want[i]) <= 500, "%s drop at %.0f want %.0f", n, r.drops[i].ms, want[i]);
    }
    // A stop bar or a fill of ≥ 1.5 s after 8 kicks counts as a breakdown (as before the
    // library switch): Schlager/rock/pop may get drops, the detection can be switched off
    for (const char *n : {"schlager_refrain", "rock_fill"}) {
        Run r = analyse(synth(n));
        printf("  %-20s drops %d (allowed)\n", n, (int)r.drops.size());
    }
    for (const char *n : {"pop_90_gaps", "schlager_kick_13", "tempo_change", "start_from_silence", "noise_only"}) {
        Run r = analyse(synth(n));
        printf("  %-20s drops %d\n", n, (int)r.drops.size());
        CHECK(r.drops.empty(), "%s drops %d", n, (int)r.drops.size());
    }
}

// ---------------- final review ----------------
// The clock finds the beat again when the music is off its phase (next song, crossfade)
// Hard cut to a song at another tempo: the clock follows within a few seconds
static void song_switch() {
    for (const char *n : {"switch_94_140", "switch_140_94"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        double cut = sig.truth.breakMs[0], want = sig.truth.bpmEnd;
        double tempo = tempoSettleMs(r, cut, want);   // from here on the shown tempo stays right
        double phase = settleMs(sig, r, cut);         // LOCK_BEATS beats in a row on the new song
        Match m = match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, cut + 5000);
        printf("  %-16s tempo right %.1f s after the cut, phase locked %.1f s, beats from +5 s recall %.3f precision %.3f\n", n,
               tempo < 0 ? -1.0 : tempo / 1000, phase < 0 ? -1.0 : phase / 1000, m.recall(), m.precision());
        CHECK(tempo >= 0 && tempo <= 3500, "%s tempo after %.0f ms", n, tempo);
        CHECK(m.recall() >= 0.9 && m.precision() >= 0.9, "%s %.3f/%.3f", n, m.recall(), m.precision());
    }
}
static void reacquire() {
    for (const char *n : {"song_gap_128_50", "song_crossfade_128_50"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        double b1 = sig.truth.breakMs[1];
        Match m = match(r.beats, sig.truth.beatsMs, BEAT_LEAD_MS, 50, b1 + 8000);
        // Same tempo, phase off by half a beat: the tempo may stay right, the phase must lock again
        double tempo = tempoSettleMs(r, b1, sig.truth.bpmEnd), phase = settleMs(sig, r, b1);
        printf("  %-22s second song recall %.3f precision %.3f, tempo right %.1f s, phase locked %.1f s after start\n",
               n, m.recall(), m.precision(), tempo < 0 ? -1.0 : tempo / 1000, phase < 0 ? -1.0 : phase / 1000);
        CHECK(m.recall() >= 0.9 && m.precision() >= 0.9, "%s second song %.3f/%.3f", n, m.recall(), m.precision());
    }
    Signal sig = synth("rolling_bass_break");
    Run r = analyse(sig);
    Match m = beatMatch(sig, r);
    printf("  %-22s recall %.3f precision %.3f bpm %.1f\n", "rolling_bass_break", m.recall(), m.precision(), bpmAtEnd(r));
    CHECK(m.recall() >= 0.9 && m.precision() >= 0.9, "rolling_bass_break %.3f/%.3f", m.recall(), m.precision());
    CHECK(fabs(bpmAtEnd(r) - 128) <= 1, "rolling_bass_break bpm %.1f", bpmAtEnd(r));
}

// No drop from a crossfade (kicks go on); stop bars, fills and short pauses may give one
static void no_false_drops() {
    for (const char *n : {"discofox_stop", "pop4_fill", "song_gap_128_50"}) {
        Run r = analyse(synth(n));
        printf("  %-22s drops %d (allowed)\n", n, (int)r.drops.size());
    }
    for (const char *n : {"song_crossfade_128_50", "hats_rise_no_drop"}) {
        Run r = analyse(synth(n));
        printf("  %-22s drops %d\n", n, (int)r.drops.size());
        CHECK(r.drops.empty(), "%s drops %d", n, (int)r.drops.size());
    }
}

// Quieter music: kicks are still detected (not after a 30 s reset)
static void quieter() {
    Signal sig = synth("volume_50");
    Run r = analyse(sig);
    double ch = sig.truth.breakMs[0];
    Match m = match(r.kicks, sig.truth.kicksMs, KICK_SHIFT, 50, ch + 2000);
    printf("  volume_50              kicks after change recall %.3f precision %.3f\n", m.recall(), m.precision());
    CHECK(m.recall() >= 0.95, "volume_50 kick recall %.3f", m.recall());
}

// millis() wraps during the music: beats go on unchanged
static void clock_wrap() {
    Signal sig = synth("edm_128");
    Run r = analyse(sig, 0xFFFFFFFFu - 20000);   // wraps 20 s into the song
    Match m = beatMatch(sig, r);
    printf("  edm_128 over wrap     recall %.3f precision %.3f\n", m.recall(), m.precision());
    CHECK(m.recall() >= 0.97 && m.precision() >= 0.97, "wrap %.3f/%.3f", m.recall(), m.precision());
}

// Steady groove (discofox, schlager, pop): the beat strength stays high on every beat, so
// Pump pulses evenly (beats with snare must not make the others look weak)
static void steady_strength() {
    for (const char *n : {"discofox_stop", "schlager_kick_13", "pop_90_gaps", "edm_128"}) {
        Signal sig = synth(n);
        Run r = analyse(sig);
        double from = musicStart(sig) + 6000;
        float mn = 1; int cnt = 0;
        for (auto &e : r.beats) {
            double t = e.ms + BEAT_LEAD_MS;
            bool inBreak = false;
            for (size_t i = 0; i + 1 < sig.truth.breakMs.size(); i += 2)
                if (t > sig.truth.breakMs[i] - 500 && t < sig.truth.breakMs[i + 1] + 3000) inBreak = true;
            if (t < from || inBreak || !e.sure) continue;
            mn = fminf(mn, e.strength); cnt++;
        }
        printf("  %-20s min strength %.2f over %d beats\n", n, mn, cnt);
        CHECK(mn >= 0.85, "%s min strength %.2f", n, mn);
    }
}

// Phase and settling per scenario with reference beats (no pass limits of its own):
// settle = until LOCK_BEATS reference beats in a row are hit, |err| from then on
static void beat_timing() {
    printf("  phase incl. %d ms lead, tolerance ±50 ms, settled = %d beats in a row\n", BEAT_LEAD_MS, LOCK_BEATS);
    for (const char *n : synthNames()) {
        Signal sig = synth(n);
        if (sig.truth.beatsMs.empty()) continue;
        Run r = analyse(sig);
        printTiming(n, timing(sig, r));
    }
}

static void debug_run() {   // SCEN=name: run with BEAT_DEBUG output
    const char *n = getenv("SCEN") ? getenv("SCEN") : "edm_128";
    analyse(synth(n));
}

struct Test { const char *name; void (*fn)(); };
static Test tests[] = {
    {"dense_steady", dense_steady},
    {"fft_sine", fft_sine},
    {"audio_load", audio_load},
    {"kick_recall", kick_recall},
    {"beats_edm", beats_edm},
    {"beats_schlager_pop", beats_schlager_pop},
    {"beats_breakdown", beats_breakdown},
    {"tempo_change", tempo_change},
    {"drop_tempo", drop_tempo},
    {"rhythm_lost", rhythm_lost},
    {"start_from_silence", start_from_silence},
    {"music_stops", music_stops},
    {"noise_beats", noise_beats},
    {"latency", latency},
    {"drops", drops},
    {"reacquire", reacquire},
    {"song_switch", song_switch},
    {"no_false_drops", no_false_drops},
    {"quieter", quieter},
    {"clock_wrap", clock_wrap},
    {"steady_strength", steady_strength},
    {"beat_timing", beat_timing},
    {"debug_kicks", debug_kicks},   // only when named
    {"debug_run", debug_run},
};

int main(int argc, char **argv) {
    for (auto &t : tests) {
        bool run = argc < 2 && strncmp(t.name, "debug", 5) != 0;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) run = true;
        if (!run) continue;
        int before = fails;
        t.fn();
        printf("%-24s %s\n", t.name, fails == before ? "ok" : "FAIL");
    }
    printf(fails ? "\n%d Fehler\n" : "\nalle ok\n", fails);
    return fails ? 1 : 0;
}
