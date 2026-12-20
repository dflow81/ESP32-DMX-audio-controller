// Beat phase and tempo after BTrack – see btrack.h (GPL-3.0, port of Adam Stark's BTrack).
// Same steps as BTrack.cpp; equation/page numbers refer to Adam Stark's PhD thesis.
#include "btrack.h"
#include <math.h>
#include <string.h>
#ifdef ARDUINO
#include "dsps_dotprod.h"
#endif

#define BT_TIGHTNESS 5.0f
#define BT_ALPHA     0.9f
#define BT_LAG_FACTOR (60.0f * 44100.0f / 512.0f)   // tempo (BPM) ↔ beat period (steps)

void BTrackCore::reset() {
    writePos = 0;
    beatPeriod = roundf(60.0f / ((512.0f / 44100.0f) * 120.0f));   // 43 steps = 120 BPM
    for (int i = 0; i < BT_LEN; i++) {
        onsetDF[i] = (i % (int)beatPeriod) == 0 ? 1.0f : 0.0f;
        cumScore[i] = 0;
    }
    for (float &v : prevDelta) v = 1;
    timeToNextPrediction = 10;
    timeToNextBeat = -1;
    justPredicted = false;
    trPeriod = -1;
}

float BTrackCore::tempoBpm() const { return BT_LAG_FACTOR / beatPeriod; }

bool BTrackCore::process(float onset) {
    // positive and never zero (BTrack: fabs + 0.0001)
    onset = fabsf(onset) + 0.0001f;
    timeToNextPrediction--;
    timeToNextBeat--;
    justPredicted = false;

    onsetDF[writePos] = onset;
    updateCumulativeScore(onset);   // reads the buffers before writePos moves on
    writePos = (writePos + 1) % BT_LEN;

    if (timeToNextPrediction == 0) {   // halfway between beats: predict the next one
        predictBeat();
        justPredicted = true;
    }
    if (timeToNextBeat == 0) {
        calculateTempo();
        return true;
    }
    return false;
}

// Log-Gaussian transition weighting over [−2 P, −P/2] (W1, eq. 3.2, p. 60)
void BTrackCore::makeTransitionWeights(float *w, int n, float period) {
    float v = -2.0f * period;
    for (int i = 0; i < n; i++, v += 1.0f) {
        float a = BT_TIGHTNESS * logf(-v / period);
        w[i] = expf(-0.5f * a * a);
    }
}

// Cumulative score (eq. 3.4): best weighted score one beat back, mixed with the new onset.
// The new onset sits at writePos (= index BT_LEN−1 of the ring after this step).
void BTrackCore::updateCumulativeScore(float onset) {
    int start = BT_LEN - (int)roundf(2.0f * beatPeriod);
    int end = BT_LEN - (int)roundf(beatPeriod / 2.0f);
    int n = end - start + 1;
    if (trPeriod != beatPeriod) {
        makeTransitionWeights(trW, n, beatPeriod);
        trN = n;
        trPeriod = beatPeriod;
    }
    // BTrack reads the buffer before adding: its index i is ring position (i + writePos)
    float maxV = 0;
    for (int i = start, k = 0; i <= end; i++, k++) {
        float v = cumScore[(i + writePos) % BT_LEN] * trW[k];
        if (v > maxV) maxV = v;
    }
    cumScore[writePos] = (1.0f - BT_ALPHA) * onset + BT_ALPHA * maxV;
}

// Beat prediction at mid-beat (W2, eq. 3.6, p. 62): run the cumulative score on into the
// future without onsets, weight it around half a period ahead, take the maximum
void BTrackCore::predictBeat() {
    int win = (int)beatPeriod;
    float *fut = work;   // [0, BT_LEN) = cumulative score, oldest first; then the future
    for (int i = 0; i < BT_LEN; i++) fut[i] = at(cumScore, i);
    int start = BT_LEN - (int)roundf(2.0f * beatPeriod);
    int end = BT_LEN - (int)roundf(beatPeriod / 2.0f);
    for (int i = BT_LEN; i < BT_LEN + win; i++, start++, end++) {
        float maxV = 0;
        for (int j = start, k = 0; j <= end; j++, k++) {
            float v = fut[j] * trW[k];
            if (v > maxV) maxV = v;
        }
        fut[i] = maxV;   // alpha 1, onset 0
    }
    float maxV = 0;
    float half = beatPeriod / 2.0f;
    for (int n = 0; n < win; n++) {
        float d = (n + 1) - half;
        float w = expf(-(d * d) / (2.0f * half * half));
        float v = fut[BT_LEN + n] * w;
        if (v > maxV) { maxV = v; timeToNextBeat = n; }
    }
    timeToNextPrediction = timeToNextBeat + (int)roundf(beatPeriod / 2.0f);
}

// Moving-mean threshold [i−8, i+7], negative parts cut (as BTrack::adaptiveThreshold)
void BTrackCore::adaptiveThreshold(float *x, int n, float *thr) {
    const int post = 7, pre = 8;
    auto mean = [&](int a, int b) {   // [a, b)
        if (b <= a) return 0.0f;
        float s = 0;
        for (int i = a; i < b; i++) s += x[i];
        return s / (b - a);
    };
    int t = n < post ? n : post;
    for (int i = 0; i <= t; i++) thr[i] = mean(1, i + pre < n ? i + pre : n);
    for (int i = t + 1; i < n - post; i++) thr[i] = mean(i - pre, i + post);
    for (int i = n - post; i < n; i++) thr[i] = mean(i - post > 1 ? i - post : 1, n);
    for (int i = 0; i < n; i++) {
        x[i] -= thr[i];
        if (x[i] < 0) x[i] = 0;
    }
}

// Tempo (eq. 3.7–3.12): ACF of the thresholded onset curve → comb filterbank → tempo
// observation 80…160 BPM → Viterbi-like step with a Gaussian transition (σ 5 states)
void BTrackCore::calculateTempo() {
    float *x = work;
    for (int i = 0; i < BT_LEN; i++) x[i] = at(onsetDF, i);
    adaptiveThreshold(x, BT_LEN, tmp);

    // Balanced ACF: r[l] / (512 − l), direct (≈ 2 per second: cheaper than an FFT's memory)
    for (int l = 0; l < BT_LEN; l++) {
        float s = 0;
#ifdef ARDUINO
        dsps_dotprod_f32(x, x + l, &s, BT_LEN - l);
#else
        for (int i = 0; i + l < BT_LEN; i++) s += x[i] * x[i + l];
#endif
        acf[l] = s / (float)(BT_LEN - l);
    }

    // Comb filterbank with a Rayleigh weighting (β 43)
    memset(comb, 0, sizeof(comb));
    const float ray = 43.0f;
    for (int i = 2; i <= 127; i++) {
        float w = ((float)(i - 1) / (ray * ray)) * expf(-((float)(i - 1) * (i - 1)) / (2.0f * ray * ray));
        for (int a = 1; a <= 4; a++)
            for (int b = 1 - a; b <= a - 1; b++)
                comb[i - 1] += acf[a * i + b - 1] * w / (2 * a - 1);
    }
    adaptiveThreshold(comb, 128, tmp);

    float obs[41], delta[41];
    for (int i = 0; i < 41; i++) {
        int i1 = (int)roundf(BT_LAG_FACTOR / (float)(2 * i + 80));
        int i2 = (int)roundf(BT_LAG_FACTOR / (float)(4 * i + 160));
        obs[i] = comb[i1 - 1] + comb[i2 - 1];
    }
    // Gaussian transition weights by state distance |j − i| (σ 5), as a table
    static float trans[41];
    if (trans[0] == 0) {
        const float norm = 1.0f / (5.0f * sqrtf(2.0f * (float)M_PI));
        for (int d = 0; d < 41; d++) trans[d] = norm * expf(-(float)(d * d) / 50.0f);
    }
    float sum = 0;
    for (int j = 0; j < 41; j++) {
        float maxV = -1;
        for (int i = 0; i < 41; i++) {
            float v = prevDelta[i] * trans[j > i ? j - i : i - j];
            if (v > maxV) maxV = v;
        }
        delta[j] = maxV * obs[j];
        sum += delta[j];
    }
    int best = 0;
    float bestV = -1;
    for (int j = 0; j < 41; j++) {
        if (sum > 0) delta[j] /= sum;
        if (delta[j] > bestV) { bestV = delta[j]; best = j; }
        prevDelta[j] = delta[j];
    }
    float p = roundf((60.0f * 44100.0f) / ((2 * best + 80) * 512.0f));
    if (p > 0) beatPeriod = p;
}
