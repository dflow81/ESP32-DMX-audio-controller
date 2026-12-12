#include "beat.h"
#include <math.h>
#include <string.h>
#include <new>
#ifdef ARDUINO
#include "dsps_dotprod.h"   // esp-dsp: dot product in assembler (~1 cycle per product)
#endif
#ifdef BEAT_DEBUG          // only for diagnosis on the PC (g++ -DBEAT_DEBUG)
#include <stdio.h>
#define DBG(...) printf(__VA_ARGS__)
#else
#define DBG(...)
#endif

// One analysis step = 512 samples at 44.1 kHz
#define STEP_MS     (512 * 1000.0 / 44100.0)   // 11.61 ms
#define ONSET_LEN   512                         // onset curve history (~5.9 s)
#define KICK_GAP_MS 170                         // two kicks at least this far apart
#define KHIST       8                           // kick-band history (steps)

// Tempo
#define LAG_MIN     26     // ~199 BPM (search range incl. margin for the interpolation)
#define LAG_MAX     76     // ~68 BPM
#define TEMPO_EVERY 8      // estimate every 8 steps (~93 ms)
#define TEMPO_SURE  0.30f  // autocorrelation peak / energy: rhythm clearly present
#define SWITCH_MS   2000   // a different tempo must win this long before the clock switches

// Beat clock
#define PHASE_GAIN  0.2f   // how strongly an onset near the expected beat pulls the clock
#define FREQ_GAIN   0.02f  // … and corrects the tempo (the autocorrelation resolves only ~0.5 %)
#define PHASE_LOST_MS 2000     // comb phase disagrees this long → the clock jumps to it
#define GRID_WIN 0.12           // a kick within ±12 % of a beat counts as "on the beat"
#define PHASE_WIN   0.2f   // onsets within ±20 % of a period count for the phase
#define ONSET_DELAY_MS 8.0 // an onset peak is seen this long after the attack (step end)

// Drops (only after an EDM groove: kick on nearly every beat, 115–150 BPM)
#define GROOVE_BEATS 16         // beats looked at …
#define GROOVE_KICK_SHARE 0.85  // … this share of them must have a kick within ±GROOVE_KICK_WIN
#define GROOVE_KICK_WIN 60.0
#define GROOVE_BPM_MIN 115
#define GROOVE_BPM_MAX 150
#define GROOVE_MEMORY_MS 60000  // the groove must have run this recently before the break
#define DROP_BREAK_MIN_BEATS 8  // no kick for 2 bars = breakdown (a stop bar or fill is shorter) …
#define DROP_BREAK_MAX_MS 30000 // … longer = music was off
#define DROP_ARM_KICKS 4        // the drop may come on one of the first kicks after the break
#define DROP_KICK_STRENGTH 0.7  // drop kick ≥ 70 % of a groove kick
#define DROP_LOCKOUT_MS 2000

// Stop rules
#define SILENCE_STOP_MS 4000    // all bands below the gates this long → stop
#define NO_KICK_STOP_MS 30000   // no kick this long (breakdown limit) → stop
#define PEAKS 16                // recent onset peaks (time, value) for phase and strength
#define KICK_REPORT_MS 15.0     // a kick is reported this long after its attack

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
    bool havePrev;
    float onset[ONSET_LEN];      // ring, newest at onsetPos-1
    int onsetPos;
    long stepNo;                 // steps since reset
    double oMean, oVar;          // ~1 s mean/variance of the onset curve (peak picking)
    float o1, o2;                // onset of the previous two steps
    double peakT[PEAKS];         // recent onset peaks: estimated attack time …
    float peakV[PEAKS];          // … and value
    int peakPos;

    // --- kicks (linear energy of the kick band) ---
    double k[KHIST];             // k[0] = this step, k[1] = previous …
    double kAvg;                 // average kick-band energy (~1 s)
    double kickPeakAvg;          // average peak of the recent kicks
    double curPeak;              // peak of the kick in progress
    bool inKick;
    uint32_t lastKickMs;
    bool anyKick;
    int kicksSeen;

    // --- tempo from kick intervals (until the rhythm tempo is sure) ---
    float kickBpm;
    int oddIntervals;
    int kickRhythm;              // consecutive kick intervals that fit the kick tempo
    float kickIv[4];             // last kick intervals (ms), for the fast tempo switch
    int kickIvPos;
    double kickRunP;             // beat period of the last regular kick run (0 = none) …
    uint32_t kickRunMs;          // … seen at

    // --- tempo from the onset curve ---
    bool sure;
    int sureCount;               // consecutive estimates above TEMPO_SURE
    double period;               // ms per beat (sure)
    double refPeriod;            // tempo from the estimate: the phase loop stays within ±2 %
    uint32_t phaseOffSince;      // the comb has disagreed with the clock's phase since (0 = agrees)
    double candPeriod;           // a different tempo that currently wins …
    uint32_t candSince;          // … since

    // --- beat clock ---
    double nextBeat;             // true time of the next beat (ms)
    double lastBeatOut;          // true time of the last output beat (−1 = none)
    double pendingBeat;          // beat whose strength is still to be measured (−1 = none)
    float barB[4];               // beat strengths of the last 4 beats
    int barPos;
    float onsetRef;              // typical onset at a beat (groove)
    float strength;

    // --- work buffers of the tempo estimate (part of Impl: allocated with the tracker) ---
    float acX[ONSET_LEN];
    float acBuf[2 * LAG_MAX + 2];
    float lagWeight[LAG_MAX + 2]; // tempo preference: log-Gauss around 120 BPM (σ 0.6 octaves)
    int acN, acNext;             // history length of the snapshot; next lag to compute (−1 = idle)
    float acZero;

    // --- drops ---
    bool beatKick[GROOVE_BEATS]; // did the clock beat have a kick? (ring)
    int beatKickPos, beatKickN;
    double evalBeat;             // clock beat whose kick is still to be checked (−1 = none)
    bool grooveSeen;
    uint32_t grooveMs;           // last time the groove was confirmed
    double grooveKickAvg;        // kick energy at report time during the groove
    int armedKicks;
    uint32_t lastGridKickMs;     // last kick on the beat (for breakdowns) …
    bool anyGridKick;
    bool dropEval, dropHadPrev;  // a kick waits for its strength (next step) …
    uint32_t dropPrevKick, dropKickMs;
    double dropKickE;
    bool silenceInBreak;         // silence (all bands below the gates ≥ 300 ms) since the last kick
    uint32_t lastDropMs;
    bool anyDrop;

    // --- time base ---
    uint32_t epoch;              // device time of the first step after the reset
    bool haveEpoch;

    // --- stop rules ---
    uint32_t silentSince;
    bool silent;

    void reset() {
        haveEpoch = false;
        memset(prevLog, 0, sizeof(prevLog));
        havePrev = false;
        memset(onset, 0, sizeof(onset));
        onsetPos = 0;
        stepNo = 0;
        oMean = oVar = 0;
        o1 = o2 = 0;
        for (int i = 0; i < PEAKS; i++) { peakT[i] = -1e9; peakV[i] = 0; }
        peakPos = 0;
        for (double &v : k) v = 0;
        kAvg = 0;
        kickPeakAvg = 0;
        curPeak = 0;
        inKick = false;
        lastKickMs = 0;
        anyKick = false;
        kicksSeen = 0;
        kickBpm = 0;
        oddIntervals = 0;
        kickRhythm = 0;
        for (float &v : kickIv) v = 0;
        kickIvPos = 0;
        kickRunP = 0;
        kickRunMs = 0;
        sure = false;
        acNext = -1;
        acN = 0;
        acZero = 0;
        for (int l = LAG_MIN; l <= LAG_MAX; l++) {
            double oct = log2(60000.0 / (l * STEP_MS) / 120.0) / 0.6;
            lagWeight[l] = (float)exp(-0.5 * oct * oct);
        }
        sureCount = 0;
        period = 0;
        candPeriod = 0;
        candSince = 0;
        refPeriod = 0;
        phaseOffSince = 0;
        nextBeat = 0;
        lastBeatOut = -1;
        pendingBeat = -1;
        onsetRef = 0;
        for (float &v : barB) v = 1;
        barPos = 0;
        strength = 1;
        silentSince = 0;
        silent = false;
        clearGroove();
        grooveKickAvg = 0;
        armedKicks = 0;
        lastGridKickMs = 0;
        anyGridKick = false;
        dropEval = dropHadPrev = false;
        dropPrevKick = dropKickMs = 0;
        dropKickE = 0;
        silenceInBreak = false;
        lastDropMs = 0;
        anyDrop = false;
    }

    void clearGroove() {
        for (bool &b : beatKick) b = false;
        beatKickPos = beatKickN = 0;
        evalBeat = -1;
        grooveSeen = false;
        grooveMs = 0;
    }

    // Groove: once the kick of a clock beat must have come (beat + window), note whether it did
    void checkGroove(uint32_t now) {
        if (evalBeat < 0 || now < evalBeat + GROOVE_KICK_WIN + KICK_REPORT_MS) return;
        bool hit = anyKick && fabs((lastKickMs - KICK_REPORT_MS) - evalBeat) <= GROOVE_KICK_WIN;
        evalBeat = -1;
        beatKick[beatKickPos] = hit;
        beatKickPos = (beatKickPos + 1) % GROOVE_BEATS;
        if (beatKickN < GROOVE_BEATS) beatKickN++;
        if (beatKickN < GROOVE_BEATS) return;
        int n = 0;
        for (bool b : beatKick) n += b;
        double bpm = 60000.0 / period;
        if (n >= GROOVE_KICK_SHARE * GROOVE_BEATS && bpm >= GROOVE_BPM_MIN && bpm <= GROOVE_BPM_MAX) {
            grooveSeen = true;
            grooveMs = now;
        }
    }

    // On every kick: arm after a breakdown that followed the groove; the first strong kick of
    // the first few is the drop. A drop uses the groove up (the next one needs a new groove).
    // The kick is reported on its rise: its strength is judged one step later (larger value)
    void armDrop(uint32_t now, uint32_t prevKick, bool hadPrev, double kickE) {
        dropEval = true;
        dropPrevKick = prevKick;
        dropHadPrev = hadPrev;
        dropKickE = kickE;
        dropKickMs = now;
    }

    bool checkDrop(uint32_t now, uint32_t prevKick, bool hadPrev, double kickE) {
        uint32_t since = hadPrev ? now - prevKick : 0;
        // A pause between songs is no breakdown: there the other bands fall silent too
        bool afterBreak = hadPrev && sure && since >= DROP_BREAK_MIN_BEATS * period &&
                          since <= DROP_BREAK_MAX_MS && !silenceInBreak;
        if (afterBreak) {
            uint32_t breakStart = now - since;
            armedKicks = grooveSeen && grooveMs + GROOVE_MEMORY_MS > breakStart ? DROP_ARM_KICKS : 0;
            DBG("D %6u break %u ms, %s, kick %.0f / avg %.0f\n", now, since,
                armedKicks ? "armed" : "no groove", kickE, grooveKickAvg);
        }
        if (armedKicks == 0) {
            if (grooveSeen && !afterBreak)   // learn only from kicks of the running groove
                grooveKickAvg = grooveKickAvg == 0 ? kickE : grooveKickAvg * 0.9 + kickE * 0.1;
            return false;
        }
        if (kickE >= grooveKickAvg * DROP_KICK_STRENGTH && (!anyDrop || now - lastDropMs >= DROP_LOCKOUT_MS)) {
            armedKicks = 0;
            anyDrop = true;
            lastDropMs = now;
            clearGroove();
            return true;
        }
        armedKicks--;
        return false;
    }

    // Spectral flux: rise of the log-compressed spectrum, per band normalized by its width
    // log2 with ~0.01 error (enough for the flux; log1pf costs ~1 µs per bin on the ESP32)
    static float fastLog2(float v) {
        union { float f; uint32_t i; } u = {v};
        float e = (float)((int)((u.i >> 23) & 255) - 128);
        u.i = (u.i & 0x007FFFFF) | 0x3F800000;   // mantissa in [1, 2)
        float m = u.f;
        return e + (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;
    }

    float onsetStrength(const float *mag) {
        float bass = 0, mid = 0, high = 0;
        for (int i = BASS_FROM; i <= HIGH_TO; i++) {
            float l = fastLog2(1.0f + mag[i] * 0.001f);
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

    // Onset peak one step back: local maximum clearly above the recent level
    void pickPeak(float o, uint32_t now) {
        double sd = sqrt(oVar);
        if (o1 > o && o1 >= o2 && o1 > oMean + 1.5 * sd && o1 > 0.01f) {
            peakT[peakPos] = now - STEP_MS - ONSET_DELAY_MS;
            peakV[peakPos] = o1;
            peakPos = (peakPos + 1) % PEAKS;
            DBG("P %6u t %.0f v %.3f\n", now, now - STEP_MS - ONSET_DELAY_MS, o1);
            onPeak(now - STEP_MS - ONSET_DELAY_MS, o1);
        }
        oMean += (o - oMean) / 86.0;
        oVar += ((o - oMean) * (o - oMean) - oVar) / 86.0;
        o2 = o1;
        o1 = o;
    }

    // Kick = steep rise of the kick-band energy (reported on the rise, not at the peak:
    // less latency). Conditions:
    //  - clearly above the lowest value of the last ~70 ms (the attack spreads over a few
    //    steps because the window is longer than the step) and above the ~1 s average
    //  - at least half as strong as the recent kicks (off-beat bass notes are weaker)
    //  - concentrated in the kick band (noise is flat across the spectrum)
    //  - above the noise gate, and KICK_GAP_MS after the previous kick
    bool detectKick(const BeatInput &in, uint32_t now) {
        memmove(k + 1, k, (KHIST - 1) * sizeof(double));
        k[0] = in.kickRaw;
        double before = k[1];
        for (int i = 2; i < KHIST; i++) before = fmin(before, k[i]);
        double perBinKick = in.kickRaw / 2, perBinSnare = in.snareRaw / 9;
        bool rises = k[0] > before * 3.0 && k[0] > kAvg * 1.8 && k[0] > in.kickGate;
        bool strongEnough = kickPeakAvg == 0 || k[0] > kickPeakAvg * 0.65;
        bool shape = perBinKick > perBinSnare * 6.0;
        bool gapOk = !anyKick || now - lastKickMs >= KICK_GAP_MS;
        kAvg += (k[0] - kAvg) / 86.0;   // ~1 s
        // No kick for a while (music got quieter, breakdown): forget the kick level quickly
        // (−6 dB in ~0.8 s), so quieter kicks count again; regular kicks (even on 1+3) keep it
        if (anyKick && now - lastKickMs > 1200) kickPeakAvg *= 0.99;
        // Strength of the kick that started in the last steps: its peak
        if (inKick) {
            if (k[0] > curPeak) curPeak = k[0];
            if (now - lastKickMs > 80) {   // peak is over → learn it
                kickPeakAvg = kickPeakAvg == 0 ? curPeak : kickPeakAvg * 0.85 + curPeak * 0.15;
                inKick = false;
            }
        }
        if (rises && strongEnough && shape && gapOk) {
            lastKickMs = now;
            anyKick = true;
            inKick = true;
            curPeak = k[0];
            return true;
        }
        return false;
    }

    // Tempo from kick intervals (as before): a missed kick (2 or 3 beats) is divided back,
    // intervals that don't fit are ignored unless 4 come in a row (tempo change)
    void kickTempo(uint32_t now, uint32_t prevKick, bool hadPrev) {
        if (!hadPrev) return;
        float diff = now - prevKick;
        if (diff <= 270 || diff >= 2000) return;
        if (kickBpm < 60) {
            if (diff < 1333) { kickBpm = 60000.0f / diff; kickRhythm = 1; }
            oddIntervals = 0;
            return;
        }
        float r = diff / (60000.0f / kickBpm);
        float beats = (r >= 0.85f && r <= 1.15f) ? 1 : (r >= 1.8f && r <= 2.2f) ? 2 :
                      (r >= 2.7f && r <= 3.3f) ? 3 : 0;
        if (beats > 0) {
            kickBpm = kickBpm * 0.8f + (60000.0f * beats / diff) * 0.2f;
            oddIntervals = 0;
            // a real rhythm is precise (±6 %); random rumble only fits the loose window by chance
            if (fabsf(r - beats) < 0.06f * beats) kickRhythm++; else kickRhythm = 0;
        } else {
            kickRhythm = 0;
            if (++oddIntervals >= 4 && diff < 1333) {
                kickBpm = 60000.0f / diff;
                oddIntervals = 0;
            }
        }
    }

    // Same tempo, half or double time (±4 %)
    static bool sameTempo(double p, double ref) {
        return fabs(p - ref) < 0.04 * ref || fabs(2 * p - ref) < 0.04 * ref || fabs(p - 2 * ref) < 0.08 * ref;
    }

    // Fast tempo switch: 4 equal kick intervals (±3 %) give a beat period; one that is not
    // the clock's (×1, ×2, ×½) replaces it right away (the onset window needs ~3 s)
    void kickRun(uint32_t now, uint32_t prevKick, bool hadPrev) {
        if (!hadPrev) return;
        kickIv[kickIvPos] = now - prevKick;
        kickIvPos = (kickIvPos + 1) % 4;
        double m = 0;
        for (float v : kickIv) m += v;
        m /= 4;
        for (float v : kickIv) if (fabs(v - m) > 0.03 * m) return;
        double p = m;
        while (p > 60000.0 / 70) p /= 2;
        if (p < 60000.0 / 180) return;
        kickRunP = p;
        kickRunMs = now;
        if (!sure) return;
        if (sameTempo(p, period)) return;
        DBG("K %6u kick run switch %.1f -> %.1f\n", now, 60000 / period, 60000 / p);
        period = p;
        refPeriod = p;
        candPeriod = 0;
        alignToLastPeak(now);
    }

    // Autocorrelation of the onset curve → best period (in steps, fractional) and its
    // strength relative to the energy of the curve
    // float on purpose: the ESP32 has no double hardware (≈ 64 k products every 8 steps)
    float acAt(const float *x, int n, int lag) {
        float sum = 0;
#ifdef ARDUINO
        dsps_dotprod_f32(x + lag, x, &sum, n - lag);
#else
        for (int i = lag; i < n; i++) sum += x[i] * x[i - lag];
#endif
        return sum / (n - lag);
    }

    void estimateTempo(uint32_t now) {
        int n = stepNo < ONSET_LEN ? (int)stepNo : ONSET_LEN;
        float *x = acX;
        float *ac = acBuf;
        // Spread over TEMPO_EVERY steps (keeps every step short): snapshot on the first,
        // a share of the lags on each following one, decision on the last
        if (stepNo % TEMPO_EVERY == 0) {
            acNext = -1;
            if (n < 2 * LAG_MAX + 40) return;      // ~2.2 s of history needed
            int start = (onsetPos - n + ONSET_LEN) % ONSET_LEN;
            float mean = 0;   // float: no double hardware on the ESP32
            for (int i = 0; i < n; i++) { x[i] = onset[(start + i) % ONSET_LEN]; mean += x[i]; }
            mean /= n;
            for (int i = 0; i < n; i++) x[i] -= mean;
            acN = n;
            acZero = acAt(x, n, 0);
            if (acZero > 0) acNext = 0;
            return;
        }
        if (acNext < 0) return;
        n = acN;
        // Lags needed: the tempo lags (LAG_MIN…LAG_MAX+1) and twice them
        const int lagsLow = LAG_MAX + 2 - LAG_MIN, lagsAll = lagsLow + (2 * LAG_MAX - (LAG_MAX + 2)) / 2 + 1;
        const int chunk = (lagsAll + TEMPO_EVERY - 2) / (TEMPO_EVERY - 1);
        for (int c = 0; c < chunk && acNext < lagsAll; c++, acNext++) {
            int l = acNext < lagsLow ? LAG_MIN + acNext : LAG_MAX + 2 + 2 * (acNext - lagsLow);
            ac[l] = acAt(x, n, l);
        }
        if (acNext < lagsAll) return;
        acNext = -1;
        double ac0 = acZero;
        float score[LAG_MAX + 2];
        int best = -1;
        for (int l = LAG_MIN; l <= LAG_MAX; l++) {
            score[l] = (ac[l] + 0.5f * ac[2 * l]) * lagWeight[l];
            if (best < 0 || score[l] > score[best]) best = l;
        }
        // Parabolic interpolation around the best lag
        double lag = best;
        if (best > LAG_MIN && best < LAG_MAX) {
            double a = score[best - 1], b = score[best], c = score[best + 1];
            double den = a - 2 * b + c;
            if (den < 0) lag = best + 0.5 * (a - c) / den;
        }
        // A bar pattern that repeats every two beats (rock: kick/snare alternate) shows up at 2·lag
        double conf = fmax(ac[best], ac[2 * best]) / ac0;
        double cand = lag * STEP_MS;
        double bpm = 60000.0 / cand;
        DBG("T %6u cand %.1f conf %.2f ac2 %.2f sure %d per %.1f kicks %d\n", now, bpm, conf, ac[2 * best] / ac0, sure, sure ? 60000 / period : 0, kicksSeen);
        if (bpm < 70 || bpm > 180) return;

        if (!sure) {
            sureCount = conf > TEMPO_SURE ? sureCount + 1 : 0;
            if (sureCount >= 3 && kicksSeen >= 4) startClock(cand, now);
            return;
        }
        checkPhase(now);
        if (conf < TEMPO_SURE * 0.5) { candPeriod = 0; return; }   // no clear rhythm: keep the tempo
        if (fabs(cand - period) / period < 0.04) {
            if (conf >= TEMPO_SURE) refPeriod = cand;
            // same tempo: the phase loop fine-tunes the period (the lag estimate is too coarse)
            candPeriod = 0;
            return;
        }
        // Different tempo: only with a clear rhythm and kicks playing (breakdowns keep the
        // tempo), must win for SWITCH_MS and clearly beat the current one
        if (conf < TEMPO_SURE || !anyKick || now - lastKickMs > SWITCH_MS) { candPeriod = 0; return; }
        if (sameTempo(cand, period)) { candPeriod = 0; return; }   // half/double time: keep the beat
        if (kickRunP > 0 && now - kickRunMs < SWITCH_MS) {     // regular kicks confirm the clock
            if (sameTempo(kickRunP, period)) { candPeriod = 0; return; }
        }
        int curLag = (int)lround(period / STEP_MS);
        double curScore = (curLag >= LAG_MIN && curLag <= LAG_MAX) ? score[curLag] : 0;
        if (score[best] < curScore * 1.1) { candPeriod = 0; return; }
        if (candPeriod == 0 || fabs(cand - candPeriod) / candPeriod > 0.04) {
            candPeriod = cand;
            candSince = now;
        } else if (now - candSince >= SWITCH_MS) {
            period = cand;
            refPeriod = cand;
            candPeriod = 0;
            alignToLastPeak(now);
        }
    }

    // Clock start (or tempo switch): phase from the most recent strong onset/kick
    void startClock(double p, uint32_t now) {
        sure = true;
        period = p;
        refPeriod = p;
        candPeriod = 0;
        alignToLastPeak(now);
    }

    // Phase: the last kick (kicks sit on the beat); without a recent kick the strongest of
    // the recent onset peaks (off-beat hats/bass are weaker than the beat)
    // Phase from the onset curve: the step offset whose comb (one tooth per period over the
    // last ≤ 8 periods) collects the most onset. Robust against off-beat kicks and hats.
    // Without enough history: the last kick, else the strongest recent peak.
    double combPhase(uint32_t now) {
        int n = stepNo < ONSET_LEN ? (int)stepNo : ONSET_LEN;
        double ps = period / STEP_MS;
        int teeth = (int)((n - ps) / ps);
        if (teeth > 8) teeth = 8;
        if (teeth >= 3) {
            int bj = 0; double bs = -1;
            for (int j = 0; j < (int)ceil(ps); j++) {
                double sum = 0;
                for (int t = 0; t < teeth; t++) {
                    int idx = j + (int)lround(t * ps);
                    sum += onset[(onsetPos - 1 - idx + 2 * ONSET_LEN) % ONSET_LEN];
                }
                if (sum > bs) { bs = sum; bj = j; }
            }
            return now - bj * STEP_MS - ONSET_DELAY_MS;
        }
        if (anyKick && now - lastKickMs < 2 * period) return lastKickMs - KICK_REPORT_MS;
        int bi = -1;
        for (int i = 0; i < PEAKS; i++)
            if (now - peakT[i] < 2 * period && (bi < 0 || peakV[i] > peakV[bi])) bi = i;
        return bi >= 0 ? peakT[bi] : now;
    }

    // Phase from the kick just reported (drop)
    void alignToKick(uint32_t now) {
        double nb = lastKickMs - KICK_REPORT_MS;
        while (nb <= now - BEAT_LEAD_MS) nb += period;
        while (lastBeatOut >= 0 && nb - lastBeatOut < 0.5 * period) nb += period;
        nextBeat = nb;
    }

    void alignToLastPeak(uint32_t now) {
        double base = combPhase(now);
        double nb = base;
        while (nb <= now - BEAT_LEAD_MS) nb += period;
        // No double beat right after the last output beat (hand-over from kick beats)
        while (lastBeatOut >= 0 && nb - lastBeatOut < 0.5 * period) nb += period;
        nextBeat = nb;
    }

    // Re-acquire: while kicks play, the comb over the onset curve must agree with the clock's
    // phase. If it points elsewhere for PHASE_LOST_MS (next song, crossfade, the clock slipped
    // half a beat), the clock jumps to it. The phase loop alone only sees ±PHASE_WIN.
    // Is t (true time) on a beat of the clock (±GRID_WIN: kicks are precise, a 16th bass note
    // lies 25 % of a beat away)? Before the clock runs: always
    bool onBeat(double t) {
        if (!sure) return true;
        double e = fmod(t - nextBeat, period);
        if (e > period / 2) e -= period;
        if (e < -period / 2) e += period;
        return fabs(e) <= GRID_WIN * period;
    }

    // Regular kicks at the clock's tempo right now (bass notes counted as kicks are irregular)
    bool steadyKicks(double now) {
        return kickRunP > 0 && now - kickRunMs < SWITCH_MS && sameTempo(kickRunP, period);
    }

    // Kicks on at least 2 of the last 8 clock beats (rock, pop, 1+3 too; not in a breakdown)
    bool kicksOnGrid() {
        if (beatKickN < 8) return true;
        int n = 0;
        for (int i = 1; i <= 8; i++) n += beatKick[(beatKickPos - i + GROOVE_BEATS) % GROOVE_BEATS];
        return n >= 2;
    }

    void checkPhase(uint32_t now) {
        if (!steadyKicks(now)) { phaseOffSince = 0; return; }
        double e = fmod(combPhase(now) - nextBeat, period);
        if (e > period / 2) e -= period;
        if (e < -period / 2) e += period;
        if (fabs(e) <= PHASE_WIN * period) { phaseOffSince = 0; return; }
        if (phaseOffSince == 0) phaseOffSince = now;
        else if (now - phaseOffSince >= PHASE_LOST_MS) {
            DBG("R %6u re-acquire phase, off by %.0f ms\n", now, e);
            alignToLastPeak(now);
            phaseOffSince = 0;
        }
    }

    // An onset peak near an expected beat pulls the clock (sanft)
    void onPeak(double t, float v) {
        if (!sure) return;
        double cands[2] = {nextBeat, nextBeat - period};
        for (double c : cands) {
            double e = t - c;
            if (fabs(e) < PHASE_WIN * period) {
                float w = onsetRef > 0 ? fminf(1.0f, v / onsetRef) : 1.0f;
                // without kicks on the beats (breakdown) the clock mostly keeps its phase
                bool locked = kicksOnGrid() && anyGridKick && t - lastGridKickMs < 2.5 * period;
                nextBeat += (locked ? PHASE_GAIN : 0.0) * w * e;
                // Persistent offset = tempo slightly off. Only while kicks sit on the beats (a
                // breakdown with a rolling bass must not drag the tempo), within ±2 % of the estimate
                if (locked) {
                    period += FREQ_GAIN * w * e;
                    period = fmin(fmax(period, refPeriod * 0.98), refPeriod * 1.02);
                }
                return;
            }
        }
    }

    // Strength of a past beat: strongest onset peak around it, relative to the groove
    void measureStrength(uint32_t now) {
        if (pendingBeat < 0 || now < pendingBeat + PHASE_WIN * period + STEP_MS * 2) return;
        float m = 0;
        for (int i = 0; i < PEAKS; i++)
            if (fabs(peakT[i] - pendingBeat) < PHASE_WIN * period && peakV[i] > m) m = peakV[i];
        if (onsetRef == 0) onsetRef = m;
        else if (m > onsetRef * 0.5f) onsetRef += 0.1f * (m - onsetRef);   // learn only from real beats
        float b = onsetRef > 0 ? fminf(1.0f, m / onsetRef) : 1.0f;
        // Strongest beat of the last bar: beats without snare (1 and 3) don't look weak next
        // to 2 and 4, only a whole quiet bar (breakdown) lowers the strength
        barB[barPos] = b;
        barPos = (barPos + 1) % 4;
        float target = fmaxf(fmaxf(barB[0], barB[1]), fmaxf(barB[2], barB[3]));
        strength = 0.5f * strength + 0.5f * target;
        pendingBeat = -1;
    }
};

BeatTracker::BeatTracker() : d(new (std::nothrow) Impl) { if (d) d->reset(); }
void BeatTracker::reset() { if (d) d->reset(); }

BeatOutput BeatTracker::process(const BeatInput &in) {
    BeatOutput out;
    if (!d) return out;
    Impl &s = *d;
    // Internal time counts from the first step after a reset: millis() may wrap (49.7 days),
    // the tracker's times (doubles) must not
    if (!s.haveEpoch) { s.epoch = in.nowMs; s.haveEpoch = true; }
    if (in.nowMs - s.epoch > 0x7FFFFFFFu) {   // ~24 days without a stop: start over
        s.reset();
        s.epoch = in.nowMs;
        s.haveEpoch = true;
    }
    uint32_t now = in.nowMs - s.epoch;

    // Onset curve + peaks
    float o = s.onsetStrength(in.mag);
    s.onset[s.onsetPos] = o;
    s.onsetPos = (s.onsetPos + 1) % ONSET_LEN;
    s.stepNo++;
    s.pickPeak(o, now);

    // Drop: the kick of the previous step, with its strength now known
    if (s.dropEval) {
        s.dropEval = false;
        out.drop = s.checkDrop(s.dropKickMs, s.dropPrevKick, s.dropHadPrev, fmax(s.dropKickE, in.kickRaw));
        s.silenceInBreak = false;
    }

    // Kicks
    uint32_t prevKick = s.lastKickMs;
    bool hadPrev = s.anyKick;
    out.kick = s.detectKick(in, now);
    if (out.kick) {
        s.kicksSeen++;
        bool onGrid = s.onBeat(now - KICK_REPORT_MS);
        s.kickTempo(now, prevKick, hadPrev);
        s.kickRun(now, prevKick, hadPrev);
        // Breakdowns and drops count only kicks on the beat: bass notes between the beats
        // (rolling or off-beat bass, also counted as kicks) must not hide the breakdown.
        // Regular kicks at the tempo off the clock's phase (next song, crossfade) are no break.
        if (onGrid || s.steadyKicks(now)) {
            s.armDrop(now, s.lastGridKickMs, s.anyGridKick, in.kickRaw);
            s.lastGridKickMs = now;
            s.anyGridKick = true;
        }
    }

    // Stop rules: silence (all bands below the gates) or a breakdown that is too long
    bool quiet = in.kickRaw < in.kickGate && in.snareRaw < in.snareGate && in.hihatRaw < in.hihatGate;
    if (quiet && !s.silent) { s.silent = true; s.silentSince = now; }
    if (!quiet) s.silent = false;
    if (s.silent && now - s.silentSince >= 300) s.silenceInBreak = true;
    bool rhythm = s.sure || s.kickBpm > 0;
    if (rhythm && ((s.silent && now - s.silentSince >= SILENCE_STOP_MS) ||
                   (s.anyKick && now - s.lastKickMs >= NO_KICK_STOP_MS))) {
        s.reset();
        return out;
    }

    s.estimateTempo(now);

    if (!s.sure) {
        // Before the rhythm tempo is sure: kicks are beats (no extra latency) – the first one
        // after a pause right away, then only while their intervals fit (rumble is irregular)
        bool firstKick = !hadPrev || now - prevKick > 2000;
        if (out.kick && (firstKick || s.kickRhythm >= 3)) {
            out.beat = true;
            out.beatMs = in.nowMs;
            s.lastBeatOut = now;
        }
        out.bpm = s.kickRhythm >= 4 ? s.kickBpm : 0;   // tempo display only for a real rhythm
        out.strength = 1;
        return out;
    }

    // Beat clock
    if (out.drop) {   // the beat sits on the drop kick right away, at full strength
        s.alignToKick(now);
        s.strength = 1;
    }
    s.measureStrength(now);
    s.checkGroove(now);
    if (now >= s.nextBeat - BEAT_LEAD_MS) {
        out.beat = true;
        out.beatMs = (uint32_t)(int32_t)lround(s.nextBeat - BEAT_LEAD_MS) + s.epoch;
        DBG("B %6u true %.0f str %.2f per %.2f\n", now, s.nextBeat, s.strength, s.period);
        s.lastBeatOut = s.nextBeat;
        s.pendingBeat = s.nextBeat;
        s.evalBeat = s.nextBeat;
        s.nextBeat += s.period;
    }
    out.bpm = (float)(60000.0 / s.period);
    out.tempoSure = true;
    out.strength = s.strength;
    return out;
}
