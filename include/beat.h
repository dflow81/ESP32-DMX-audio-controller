#pragma once
// Beat tracking without Arduino (tested on the PC with tools/beat_test.cpp):
// onset curve from the spectrum → kicks, tempo (autocorrelation), beat clock, drops.
// Called once per analysis step (FFT_HOP samples, 11.6 ms) by the audio task.
#include <stdint.h>

#define BEAT_LEAD_MS 40   // beats are output this much early (microphone/FFT/DMX latency)

struct BeatInput {
    const float *mag;        // magnitude spectrum, FFT_N/2 bins (fft_mag.h)
    uint32_t nowMs;          // time of this step (end of the window)
    double kickRaw, snareRaw, hihatRaw;      // band energies (as state.kickEnergy & co.)
    double kickGate, snareGate, hihatGate;   // noise gates; all bands below → "silence"
};

struct BeatOutput {
    bool kick = false;       // real kick in the music (standby, display, drops)
    bool beat = false;       // beat of the beat clock (or a kick before the tempo is sure)
    uint32_t beatMs = 0;     // time of that beat (already BEAT_LEAD_MS early)
    float strength = 1.0f;   // 0…1: how strongly recent beats were really in the music
    float bpm = 0;           // 0 = no tempo
    bool tempoSure = false;  // tempo found from the rhythm (not only from kick intervals)
    bool drop = false;       // drop after an EDM breakdown
};

class BeatTracker {
public:
    BeatTracker();
    bool ok() const { return d != nullptr; }   // false: not enough memory
    void reset();
    BeatOutput process(const BeatInput &in);
private:
    struct Impl;
    Impl *d;
};
