#include "beat.h"
#include <math.h>
#include <string.h>

// One analysis step = 512 samples at 44.1 kHz
#define STEP_MS     (512 * 1000.0 / 44100.0)   // 11.61 ms
#define ONSET_LEN   512                         // onset curve history (~5.9 s)
#define KICK_GAP_MS 170                         // two kicks at least this far apart

// Bands of the onset curve (FFT bins, 1 bin ≈ 43 Hz)
#define BASS_FROM 1
#define BASS_TO   4      //  43 – 172 Hz
#define MID_FROM  5
#define MID_TO    46     // 215 – 2000 Hz
#define HIGH_FROM 47
#define HIGH_TO   372    // 2 – 16 kHz

struct BeatTracker::Impl {
    // --- onset curve ---
    float prevLog[HIGH_TO + 1];
    bool havePrev = false;
    float onset[ONSET_LEN];      // ring, newest at onsetPos-1
    int onsetPos = 0;
    long stepNo = 0;

    // --- kicks (linear energy of the kick band) ---
#define KHIST 8
    double k[KHIST];             // k[0] = this step, k[1] = previous …
    double kAvg = 0;             // average kick-band energy (~1 s)
    double kickPeakAvg = 0;      // average peak of the recent kicks
    double curPeak = 0;          // peak of the kick in progress
    bool inKick = false;
    uint32_t lastKickMs = 0;
    bool anyKick = false;

    void reset() {
        memset(prevLog, 0, sizeof(prevLog));
        havePrev = false;
        memset(onset, 0, sizeof(onset));
        onsetPos = 0;
        stepNo = 0;
        for (double &v : k) v = 0;
        kAvg = 0;
        kickPeakAvg = 0;
        curPeak = 0;
        inKick = false;
        lastKickMs = 0;
        anyKick = false;
    }

    // Spectral flux: rise of the log-compressed spectrum, per band normalized by its width
    float onsetStrength(const float *mag) {
        float bass = 0, mid = 0, high = 0;
        for (int i = BASS_FROM; i <= HIGH_TO; i++) {
            float l = log1pf(mag[i] / 1000.0f);
            float d = havePrev ? l - prevLog[i] : 0;
            prevLog[i] = l;
            if (d <= 0) continue;
            if (i <= BASS_TO) bass += d;
            else if (i <= MID_TO) mid += d;
            else high += d;
        }
        havePrev = true;
        return bass / (BASS_TO - BASS_FROM + 1) + 0.5f * mid / (MID_TO - MID_FROM + 1) +
               0.25f * high / (HIGH_TO - HIGH_FROM + 1);
    }

    // Kick = steep rise of the kick-band energy (reported on the rise, not at the peak:
    // less latency). Conditions:
    //  - clearly above the lowest value of the last ~70 ms (the attack spreads over a few
    //    steps because the window is longer than the step) and above the ~1 s average
    //  - at least half as strong as the recent kicks (off-beat bass notes are weaker)
    //  - concentrated in the kick band (noise is flat across the spectrum)
    //  - above the noise gate, and KICK_GAP_MS after the previous kick
    bool detectKick(const BeatInput &in) {
        memmove(k + 1, k, (KHIST - 1) * sizeof(double));
        k[0] = in.kickRaw;
        double before = k[1];
        for (int i = 2; i < KHIST; i++) before = fmin(before, k[i]);
        double perBinKick = in.kickRaw / 2, perBinSnare = in.snareRaw / 9;
        bool rises = k[0] > before * 3.0 && k[0] > kAvg * 1.8 && k[0] > in.kickGate;
        bool strongEnough = kickPeakAvg == 0 || k[0] > kickPeakAvg * 0.65;
        bool shape = perBinKick > perBinSnare * 6.0;
        bool gapOk = !anyKick || in.nowMs - lastKickMs >= KICK_GAP_MS;
        kAvg += (k[0] - kAvg) / 86.0;   // ~1 s
        // Strength of the kick that started in the last steps: its peak
        if (inKick) {
            if (k[0] > curPeak) curPeak = k[0];
            if (in.nowMs - lastKickMs > 80) {   // peak is over → learn it
                kickPeakAvg = kickPeakAvg == 0 ? curPeak : kickPeakAvg * 0.85 + curPeak * 0.15;
                inKick = false;
            }
        }
        if (rises && strongEnough && shape && gapOk) {
            lastKickMs = in.nowMs;
            anyKick = true;
            inKick = true;
            curPeak = k[0];
            return true;
        }
        return false;
    }
};

BeatTracker::BeatTracker() : d(new Impl) { d->reset(); }
void BeatTracker::reset() { d->reset(); }

BeatOutput BeatTracker::process(const BeatInput &in) {
    BeatOutput out;
    Impl &s = *d;
    s.onset[s.onsetPos] = s.onsetStrength(in.mag);
    s.onsetPos = (s.onsetPos + 1) % ONSET_LEN;
    s.stepNo++;
    out.kick = s.detectKick(in);
    return out;
}
