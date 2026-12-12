#pragma once
// Generated test signals with known truth (beats, kicks, drops) for tools/beat_test.cpp.
// Samples are in the scale of the device (raw >> 14 of the INMP441, music peaks ~±30000).
#include <vector>

#define SYNTH_RATE 44100

struct Truth {
    std::vector<double> beatsMs;   // every quarter note of the basic tempo while music plays
    std::vector<double> kicksMs;   // every kick
    std::vector<double> dropsMs;   // expected drops
    std::vector<double> breakMs;   // [start, end] pairs of breakdowns (beats run on, damped)
    double silenceFromMs = -1;     // music stops here (−1 = never)
    double bpmEnd = 0;             // tempo at the end
};

struct Signal {
    std::vector<float> samples;
    Truth truth;
};

// Names: see synthNames(); unknown name → empty signal
Signal synth(const char *scenario);
const std::vector<const char *> &synthNames();
// Room noise only (for the calibration of the noise gates in the tests)
Signal synthSilence(double seconds);
