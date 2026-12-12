// PC tests for the audio analysis (FFT, onset, kick, tempo, beat clock, drops).
// Build + run (all scenarios, or name some):
//   g++ -std=gnu++11 -O2 -Wall -Iinclude -Itools tools/beat_test.cpp tools/beat_synth.cpp
//       tools/host_fft.cpp src/beat.cpp -o beat_test && ./beat_test [name …]
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "fft_mag.h"
#include "beat.h"
#include "beat_synth.h"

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

static Run analyse(const Signal &sig) {
    Gates g = calibrate();
    BeatTracker bt;
    Run r;
    steps(sig, [&](const float *mag, uint32_t now, double k, double s, double h) {
        BeatInput in;
        in.mag = mag; in.nowMs = now;
        in.kickRaw = k; in.snareRaw = s; in.hihatRaw = h;
        in.kickGate = g.k; in.snareGate = g.s; in.hihatGate = g.h;
        BeatOutput o = bt.process(in);
        if (o.kick) r.kicks.push_back({(double)now, o.strength, o.bpm, o.tempoSure});
        if (o.beat) r.beats.push_back({(double)o.beatMs, o.strength, o.bpm, o.tempoSure});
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
                   double tol, double fromMs, double toMs = 1e12) {
    Match m;
    std::vector<bool> used(truth.size(), false);
    double errSum = 0;
    for (auto &e : ev) {
        double t = e.ms + shift;
        if (t < fromMs || t > toMs) continue;
        int best = -1; double bd = tol;
        for (size_t i = 0; i < truth.size(); i++)
            if (!used[i] && fabs(truth[i] - t) <= bd) { bd = fabs(truth[i] - t); best = (int)i; }
        if (best >= 0) { used[best] = true; m.hit++; errSum += t - truth[best]; }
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

struct Test { const char *name; void (*fn)(); };
static Test tests[] = {
    {"fft_sine", fft_sine},
    {"kick_recall", kick_recall},
    {"debug_kicks", debug_kicks},   // only when named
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
