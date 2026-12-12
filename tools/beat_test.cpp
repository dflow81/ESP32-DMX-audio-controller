// PC tests for the audio analysis (FFT, onset, kick, tempo, beat clock, drops).
// Build + run (all scenarios, or name some):
//   g++ -std=gnu++11 -O2 -Wall -Iinclude -Itools tools/beat_test.cpp tools/beat_synth.cpp
//       tools/host_fft.cpp src/beat.cpp -o beat_test && ./beat_test [name …]
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "fft_mag.h"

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

struct Test { const char *name; void (*fn)(); };
static Test tests[] = {
    {"fft_sine", fft_sine},
};

int main(int argc, char **argv) {
    for (auto &t : tests) {
        bool run = argc < 2;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) run = true;
        if (!run) continue;
        int before = fails;
        t.fn();
        printf("%-24s %s\n", t.name, fails == before ? "ok" : "FAIL");
    }
    printf(fails ? "\n%d Fehler\n" : "\nalle ok\n", fails);
    return fails ? 1 : 0;
}
