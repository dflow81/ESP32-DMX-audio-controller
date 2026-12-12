// Window + FFT + magnitude with esp-dsp (hardware-optimized, several times faster than arduinoFFT)
#include "fft_mag.h"
#include <math.h>
#include "dsps_fft2r.h"

#include <stdlib.h>

// Allocated in fftMagInit() (audio task start), not statically: in the GitHub update mode
// the audio task doesn't run and HTTPS needs this RAM.
static float *window;
static float *buf;     // interleaved re/im, FFT_N complex values
static float *table;   // sin/cos table

float *fftInput() { return buf; }

bool fftMagInit() {
    if (window && buf && table) return true;
    if (!window) window = (float *)malloc(FFT_N * sizeof(float));
    if (!buf)    buf    = (float *)aligned_alloc(16, FFT_N * 2 * sizeof(float));
    if (!table)  table  = (float *)aligned_alloc(16, FFT_N * sizeof(float));
    if (!window || !buf || !table) return false;
    dsps_fft2r_init_fc32(table, FFT_N);
    for (int i = 0; i < FFT_N; i++) window[i] = 0.54f - 0.46f * cosf(2 * (float)M_PI * i / (FFT_N - 1));
    return true;
}

void fftMagnitude(float *mag) {
    // Spread the input (first FFT_N floats of buf) to re/im pairs, from the back so that
    // no sample is overwritten before it was read
    for (int i = FFT_N - 1; i >= 0; i--) { float v = buf[i] * window[i]; buf[2 * i + 1] = 0; buf[2 * i] = v; }
    dsps_fft2r_fc32(buf, FFT_N);
    dsps_bit_rev_fc32(buf, FFT_N);
    for (int k = 0; k < FFT_N / 2; k++) {
        float r = buf[2 * k], m = buf[2 * k + 1];
        mag[k] = sqrtf(r * r + m * m);
    }
}
