#pragma once
// Audio share for /api/load: compute time of one analysis step relative to its duration.
// A step starts every FFT_HOP samples (the 1024-sample window overlaps by half),
// at 44.1 kHz every 11.61 ms. Arduino-free so the PC tests can check it.
#include <math.h>
#include <stdint.h>
#include "fft_mag.h"

// Duration of one analysis step in µs at the sample rate actually used (0 = unknown)
inline uint32_t audioStepUs(float sampleRate) {
    return sampleRate > 0 ? (uint32_t)lroundf(FFT_HOP * 1e6f / sampleRate) : 0;
}

// Compute time as a share of the step in % (0 when the step is unknown)
inline int audioLoadPercent(uint32_t us, uint32_t stepUs) {
    return stepUs ? (int)((uint64_t)us * 100 / stepUs) : 0;
}
