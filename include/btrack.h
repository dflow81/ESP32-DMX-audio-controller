#pragma once
// Beat phase and tempo after BTrack (Adam Stark, Queen Mary University of London,
// https://github.com/adamstark/BTrack, GPL-3.0): port of its core for one onset value per
// analysis step (hop 512 at 44.1 kHz, so no resampling), in float and without an FFT
// library. Used by beat.cpp as the phase reference of the beat clock.
//
// Copyright (C) 2008-2014 Queen Mary University of London (original algorithm and code)
// Copyright (C) 2026 David Wolf (port)
// This program is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
#include <stdint.h>

#define BT_LEN 512   // onset/cumulative score history (steps, ~5.9 s)

class BTrackCore {
public:
    void reset();
    // One onset value per step. Returns true when a beat falls into this step.
    bool process(float onset);
    // Steps until the predicted next beat (valid after the first prediction; −1 = none)
    int stepsToNextBeat() const { return timeToNextBeat; }
    // A new prediction was made in the last process() call (mid-beat)
    bool predicted() const { return justPredicted; }
    float beatPeriodSteps() const { return beatPeriod; }   // 80 … 160 BPM
    float tempoBpm() const;

private:
    void updateCumulativeScore(float onset);
    void predictBeat();
    void calculateTempo();
    void makeTransitionWeights(float *w, int n, float period);
    static void adaptiveThreshold(float *x, int n, float *tmp);
    float at(const float *ring, int i) const { return ring[(i + writePos) % BT_LEN]; }

    float onsetDF[BT_LEN];          // ring buffers, index 0 = oldest (see at())
    float cumScore[BT_LEN];
    int writePos = 0;
    float work[BT_LEN + 160];       // ACF input / future cumulative score
    float acf[BT_LEN];
    float comb[128];
    float tmp[BT_LEN];
    float prevDelta[41];
    float beatPeriod = 43;
    int timeToNextPrediction = 10;
    int timeToNextBeat = -1;
    bool justPredicted = false;
    // transition weighting cache (depends on beatPeriod only)
    float trW[200];
    int trN = 0;
    float trPeriod = -1;
};
