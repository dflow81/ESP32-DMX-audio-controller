// Reference FFT for the PC tests (same interface and scale as src/fft_mag.cpp)
#include <math.h>
#include "fft_mag.h"

static float window[FFT_N];
static float re[FFT_N], im[FFT_N], input[FFT_N];

float *fftInput() { return input; }

bool fftMagInit() {
    for (int i = 0; i < FFT_N; i++) window[i] = 0.54f - 0.46f * cosf(2 * (float)M_PI * i / (FFT_N - 1));
    return true;
}

void fftMagnitude(float *mag) {
    for (int i = 0; i < FFT_N; i++) { re[i] = input[i] * window[i]; im[i] = 0; }
    for (int i = 1, j = 0; i < FFT_N; i++) {          // bit reversal
        int bit = FFT_N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= FFT_N; len <<= 1) {
        double ang = -2 * M_PI / len;
        for (int i = 0; i < FFT_N; i += len) {
            for (int k = 0; k < len / 2; k++) {
                float wr = (float)cos(ang * k), wi = (float)sin(ang * k);
                float ur = re[i + k], ui = im[i + k];
                float vr = re[i + k + len / 2] * wr - im[i + k + len / 2] * wi;
                float vi = re[i + k + len / 2] * wi + im[i + k + len / 2] * wr;
                re[i + k] = ur + vr; im[i + k] = ui + vi;
                re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
            }
        }
    }
    for (int k = 0; k < FFT_N / 2; k++) mag[k] = sqrtf(re[k] * re[k] + im[k] * im[k]);
}
