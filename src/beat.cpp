#include "beat.h"
#include "btrack.h"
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
// Drop diagnosis (PC or device: -DBEAT_DEBUG_DROP): only the few lines about breaks/grooves
#if defined(BEAT_DEBUG) || defined(BEAT_DEBUG_DROP)
#include <stdio.h>
#define DBGD(...) printf(__VA_ARGS__)
#else
#define DBGD(...)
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
#define RHYTHM_LOST_MS 8000 // no confirmation of the clock this long → clock stops
                            // (rubato, a waltz without drums; not in a breakdown after a groove)
#define RESTART_SURE 22     // after that: ~2 s of clear rhythm before the clock starts again
// Fast switch (next song at another tempo): a second estimate over only the last ~3 s sees the
// new tempo while the long window still holds the old song
#define SHORT_N      256    // steps of the short window (~3 s)
#define FAST_CONF    0.20f  // short estimate at least this confident …
#define FAST_OLD_FIT 0.40f  // … the clock's tempo there at most 40 % as strong …
#define FAST_N       6      // … for this many estimates in a row (~0.56 s, same tempo ±3 %)
#define FAST_KICK_MS 2500   // … and the kicks of the last 2.5 s on its eighth-note grid
#define FAST_HOLD_MS 4000   // after a fast switch the long window (old song) may not switch back
// Dense music (vocals, guitars, fills over the drums) keeps the confidence at 0.1–0.2 although
// the estimate sits on the right tempo: an estimate that stays within ±2 % this long counts
// as a clear rhythm as well (start and confirmation) – if the kicks sit on its grid or
// repeat a pattern
#define STABLE_CONF  0.08f  // … if at least this confident (noise jumps around below it)
#define STABLE_N     16     // estimates in a row (~1.5 s)
#define STABLE_RESTART_N 32 // after the clock stopped for lack of rhythm (~3 s)

// Beat clock
#define PHASE_GAIN  0.2f   // how strongly an onset near the expected beat pulls the clock
#define FREQ_GAIN   0.02f  // … and corrects the tempo (the autocorrelation resolves only ~0.5 %)
#define PHASE_LOST_MS 2000     // comb phase disagrees this long → the clock jumps to it
#define GRID_WIN 0.12           // a kick within ±12 % of a beat counts as "on the beat"
#define KICK_RING 8             // kick grid: of the last 8 kicks …
#define KICK_GRID_MIN 5         // … at least 5 on one beat grid …
#define KICK_GRID_TOL 40.0      // … within ±40 ms
// BTrack (btrack.h) sets the phase: its beats are steadier than our kicks and onset peaks in
// syncopated or dense music (kicks off the beat, fills, vocals)
#define BT_DELAY_MS 5.0         // a BTrack beat in this step lies this far back
#define BT_PHASE_GAIN 0.25      // share of a BTrack beat's offset taken over by the clock …
#define BT_PHASE_WIN 0.15       // … within ±15 % of a period
#define BT_JUMP_MIN 0.4         // ≥ 40 % of a period off (off-beat, not a 16th: rolling bass) …
#define BT_JUMP_N 6             // … this many BTrack beats in a row (same offset ±10 %) → jump
#define BT_TEMPO_MS 3000        // BTrack's tempo held this long: it confirms a stable estimate
#define KICK_PHASE_GAIN 0.3     // share of a kick's offset taken over by the clock …
#define KICK_PHASE_WIN 45.0     // … for kicks within ±45 ms of the beat
#define PHASE_WIN   0.2f   // onsets within ±20 % of a period count for the phase
#define ONSET_DELAY_MS 8.0 // an onset peak is seen this long after the attack (step end)

// Kicks on the clock beats (ring): do kicks mark the beat?
#define GROOVE_BEATS 16
#define GROOVE_KICK_WIN 60.0    // a kick within ±60 ms of a clock beat marks it

// Drops (as before the library switch). Typical drop: groove running → breakdown without
// kick → kick comes back strong. Techno often has several in a row (break → one bar of kick →
// break → drop), so after a breakdown only a short debounce applies. Second path: sudden
// strong energy jump during a groove. Drop detection can be switched off in the web UI.
#define DROP_BREAK_MIN_MS    1500   // no kick this long = breakdown
#define DROP_BREAK_MAX_MS   30000   // longer pauses = music was off, no drop
#define DROP_MIN_GROOVE_KICKS   8   // a groove of this many consecutive kicks …
#define DROP_GROOVE_MEMORY_MS 60000 // … must have run within this time before the break
#define DROP_ARM_KICKS          4   // the drop may come on one of the first kicks after the break
#define DROP_KICK_STRENGTH    0.7   // drop kick ≥ 70 % of a normal kick
#define DROP_SOFT_KICK        0.5   // softer kicks (breakdown, filtered build-up) use no chance …
#define DROP_ARMED_MAX_MS   20000   // … so armed lasts this long at most
#define DROP_ENERGY_RATIO     2.0   // short/long energy jump for the second path
#define DROP_LOCKOUT_MS      2000   // after a breakdown: only debounce
// Third path: build-up. The hi-hats (and risers, snare rolls) rise steeply for seconds while
// the kick may run on; the drop is the first strong kick that stands out from the build-up's
// kicks (they are filtered or quieter) or follows a short pause
#define BUILD_SAMPLE_STEPS     43   // hi-hat level sampled every ~0.5 s …
#define BUILD_HIST             32   // … over the last 16 s
#define BUILD_RATIO           3.0   // build-up: level ≥ 3 × the lowest of the last 16 s (not silence) …
#define BUILD_RISE           1.15   // … and rising steadily: 1 s average ≥ 1.15 × that of 2 s
                                    // before, which is ≥ 1.15 × that of another 2 s before
#define BUILD_DROP_MS        2500   // the drop must come this soon after the build-up was seen
#define BUILD_KICK_JUMP       1.3   // drop kick ≥ 1.3 × the build-up's kicks …
#define BUILD_GAP             1.6   // … or after a pause 1.6 × the build-up's longest kick gap
#define BUILD_KICKS             4   // build-up kicks needed before the comparison counts
#define DROP_ENERGY_LOCKOUT_MS 8000 // energy path: rarer, more prone to false alarms
#define DROP_ENERGY_SETTLE 600     // energy path only after ~7 s (long average settled after a reset)
#define ENERGY_FROM 2               // energy over bins 2…249 (86 Hz – 10.7 kHz)
#define ENERGY_TO 249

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
    double kickRing[KICK_RING];  // true times of the last kicks (for the kick grid)
    int kickRingPos, kickRingN;
    float kickIv[4];             // last kick intervals (ms), for the fast tempo switch
    int kickIvPos;
    double kickRunP;             // beat period of the last regular kick run (0 = none) …
    uint32_t kickRunMs;          // … seen at

    // --- tempo from the onset curve ---
    bool sure;
    int sureCount;               // consecutive estimates above TEMPO_SURE
    double stableCand;           // tempo the estimate has stayed at (±2 %) …
    int stableCount;             // … for this many estimates in a row (see STABLE_N)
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
    float acS[2 * LAG_MAX + 2];  // the same over the last SHORT_N steps
    float acSZero;
    double fastCand;             // tempo of the short window that differs from the clock …
    int fastN;                   // … for this many estimates
    uint32_t fastMs;             // last fast switch (0 = none)

    // --- kicks on the clock beats ---
    bool beatKick[GROOVE_BEATS]; // did the clock beat have a kick? (ring)
    int beatKickPos, beatKickN;
    double evalBeat;             // clock beat whose kick is still to be checked (−1 = none)
    uint32_t lastGridKickMs;     // last kick on the beat …
    bool anyGridKick;

    // --- drops ---
    int grooveKicks;             // consecutive kicks (gap < DROP_BREAK_MIN_MS)
    uint32_t grooveSeenMs;       // last kick while a groove of ≥ DROP_MIN_GROOVE_KICKS ran
    bool anyGroove;
    int armedKicks;              // > 0: breakdown after a groove, drop expected on the next kicks
    uint32_t armedSince;
    double dropKickAvg;          // strength of a normal kick
    double energyShort, energyLong;   // energy of the last ~70 ms / ~2.3 s
    int energySteps;             // steps since the reset (long average starts at 0)
    bool dropEval, dropHadPrev;  // a kick waits for its strength (next step) …
    uint32_t dropPrevKick, dropKickMs;
    double dropKickE;
    uint32_t lastDropMs;
    bool anyDrop;
    double hatLevel;             // hi-hat band, ~0.25 s average
    double hatHist[BUILD_HIST];  // sampled every BUILD_SAMPLE_STEPS (ring)
    int hatHistPos, hatHistN, hatSampleStep;
    bool building;               // a build-up is running …
    uint32_t buildMs;            // … last seen at
    double buildKickAvg;         // kick strength during the build-up …
    int buildKickN;              // … from this many kicks
    uint32_t buildIvMax;         // longest kick interval during the build-up

    // --- rhythm still there? ---
    uint32_t rhythmMs;           // last tempo estimate that fitted the clock
    uint32_t clockGrooveMs;      // last time kicks marked the clock's beats …
    bool clockGroove;            // … at all since the clock started
    bool rhythmLost;             // the clock stopped for lack of rhythm (restart needs more)

    // --- time base ---
    uint32_t epoch;              // device time of the first step after the reset
    bool haveEpoch;

    // --- stop rules ---
    uint32_t silentSince;
    bool silent;

    // --- BTrack (phase reference) ---
    BTrackCore bt;
    double btPeriod;             // its beat length (ms) …
    uint32_t btPeriodSince;      // … unchanged (±4 %) since
    uint32_t btLockMs;           // last BTrack beat at the clock's tempo
    bool btLock;
    int btOffN;                  // BTrack beats in a row far off the clock's phase …
    double btOffE;               // … by about this much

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
        for (double &v : kickRing) v = 0;
        kickRingPos = kickRingN = 0;
        kickIvPos = 0;
        kickRunP = 0;
        kickRunMs = 0;
        sure = false;
        acNext = -1;
        acN = 0;
        acZero = 0;
        acSZero = 0;
        fastCand = 0;
        fastN = 0;
        fastMs = 0;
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
        bt.reset();
        btPeriod = 0;
        btPeriodSince = 0;
        btLockMs = 0;
        btLock = false;
        btOffN = 0;
        btOffE = 0;
        lastBeatOut = -1;
        pendingBeat = -1;
        onsetRef = 0;
        for (float &v : barB) v = 1;
        barPos = 0;
        strength = 1;
        silentSince = 0;
        silent = false;
        rhythmMs = 0;
        clockGrooveMs = 0;
        clockGroove = false;
        rhythmLost = false;
        stableCand = 0;
        stableCount = 0;
        clearBeatKicks();
        lastGridKickMs = 0;
        anyGridKick = false;
        grooveKicks = 0;
        grooveSeenMs = 0;
        anyGroove = false;
        armedKicks = 0;
        armedSince = 0;
        dropKickAvg = 0;
        energyShort = energyLong = 0;
        energySteps = 0;
        dropEval = dropHadPrev = false;
        dropPrevKick = dropKickMs = 0;
        dropKickE = 0;
        lastDropMs = 0;
        anyDrop = false;
        hatLevel = 0;
        for (double &v : hatHist) v = 0;
        hatHistPos = hatHistN = hatSampleStep = 0;
        building = false;
        buildMs = 0;
        buildKickAvg = 0;
        buildKickN = 0;
        buildIvMax = 0;
    }

    void clearBeatKicks() {
        for (bool &b : beatKick) b = false;
        beatKickPos = beatKickN = 0;
        evalBeat = -1;
    }

    // Once the kick of a clock beat must have come (beat + window), note whether it did
    void checkBeatKick(uint32_t now) {
        if (evalBeat < 0 || now < evalBeat + GROOVE_KICK_WIN + KICK_REPORT_MS) return;
        bool hit = anyKick && fabs((lastKickMs - KICK_REPORT_MS) - evalBeat) <= GROOVE_KICK_WIN;
        evalBeat = -1;
        beatKick[beatKickPos] = hit;
        beatKickPos = (beatKickPos + 1) % GROOVE_BEATS;
        if (beatKickN < GROOVE_BEATS) beatKickN++;
    }

    // The kick is reported on its rise: its strength is judged one step later (larger value)
    // Build-up: hi-hat level steeply rising over the last seconds
    void trackBuildUp(double hat, double gate, uint32_t now) {
        hatLevel += (hat - hatLevel) / 21.0;
        if (++hatSampleStep < BUILD_SAMPLE_STEPS) return;
        hatSampleStep = 0;
        hatHist[hatHistPos] = hatLevel;
        hatHistPos = (hatHistPos + 1) % BUILD_HIST;
        if (hatHistN < BUILD_HIST) { hatHistN++; return; }
        double lo = hatHist[0];
        for (double v : hatHist) lo = fmin(lo, v);
        // 1 s averages: now, 2 s and 4 s ago
        auto avg1s = [&](int back) {
            return 0.5 * (hatHist[(hatHistPos - 1 - back + 2 * BUILD_HIST) % BUILD_HIST] +
                          hatHist[(hatHistPos - 2 - back + 2 * BUILD_HIST) % BUILD_HIST]);
        };
        double l0 = avg1s(0), l2 = avg1s(4), l4 = avg1s(8);
        bool b = lo >= gate && l0 >= BUILD_RATIO * lo && l0 >= BUILD_RISE * l2 && l2 >= BUILD_RISE * l4;
        if (b && !building) { DBGD("U %6u build-up (hats x%.1f, x%.2f, x%.2f)\n", now, l0 / lo, l0 / l2, l2 / l4); buildKickAvg = 0; buildKickN = 0; buildIvMax = 0; }
        building = b;
        if (b) buildMs = now;
    }

    void armDrop(uint32_t now, uint32_t prevKick, bool hadPrev, double kickE) {
        dropEval = true;
        dropPrevKick = prevKick;
        dropHadPrev = hadPrev;
        dropKickE = kickE;
        dropKickMs = now;
    }

    // On every kick: after a breakdown (1.5–30 s without kick) that followed a groove, the
    // first strong kick of the first 4 is the drop. Or: strong kick during a groove with a
    // sudden energy jump.
    bool checkDrop(uint32_t now, uint32_t prevKick, bool hadPrev, double kickE) {
        uint32_t since = hadPrev ? now - prevKick : 0;
        bool afterBreak = hadPrev && since >= DROP_BREAK_MIN_MS && since <= DROP_BREAK_MAX_MS;
        if (afterBreak) {
            // arm only if a real groove ran shortly before – also across a short interlude
            uint32_t breakStart = now - since;
            armedKicks = anyGroove && breakStart - grooveSeenMs < DROP_GROOVE_MEMORY_MS ? DROP_ARM_KICKS : 0;
            armedSince = now;
            grooveKicks = 0;
        } else if (hadPrev && since > DROP_BREAK_MAX_MS) {
            armedKicks = 0;   // music was off: start from scratch
            grooveKicks = 0;
        }
        grooveKicks++;
        if (grooveKicks >= DROP_MIN_GROOVE_KICKS) {
            if (!anyGroove || now - grooveSeenMs > DROP_BREAK_MIN_MS) DBGD("G %6u groove on\n", now);
            grooveSeenMs = now;
            anyGroove = true;
        }
        bool strongKick = dropKickAvg > 0 && kickE >= dropKickAvg * DROP_KICK_STRENGTH;
        double ratio = energyShort / (energyLong + 1.0);
        if (afterBreak)
            DBGD("D %6u break %u ms, %s, kick %.0f / avg %.0f, ratio %.2f\n", now, since,
                 armedKicks ? "armed" : "no groove", kickE, dropKickAvg, ratio);
        // only kicks of the running groove learn the kick strength (not the first after a break)
        if (!afterBreak && armedKicks == 0)
            dropKickAvg = dropKickAvg == 0 ? kickE : dropKickAvg * 0.9 + kickE * 0.1;
        bool breakdownDrop = false;
        if (armedKicks > 0 && now - armedSince > DROP_ARMED_MAX_MS) armedKicks = 0;
        if (armedKicks > 0) {
            if (strongKick && (!anyDrop || now - lastDropMs >= DROP_LOCKOUT_MS)) {
                breakdownDrop = true;
                armedKicks = 0;
            } else if (kickE >= dropKickAvg * DROP_SOFT_KICK) {
                armedKicks--;   // not strong enough – wait for the next kick
            }   // the new kick detection also finds the soft breakdown kicks: they use no chance
        }
        // build-up path
        bool buildRecent = buildMs > 0 && now - buildMs < BUILD_DROP_MS;
        bool buildDrop = false;
        if (!breakdownDrop && buildRecent) {
            bool grooveBefore = anyGroove && now - grooveSeenMs < DROP_GROOVE_MEMORY_MS;
            bool stands = buildKickN >= BUILD_KICKS && kickE >= BUILD_KICK_JUMP * buildKickAvg;
            bool pause = buildKickN >= BUILD_KICKS && hadPrev && since > BUILD_GAP * buildIvMax;
            if (grooveBefore && strongKick && (stands || pause) && (!anyDrop || now - lastDropMs >= DROP_LOCKOUT_MS)) {
                buildDrop = true;
                buildMs = 0;
                building = false;
                hatHistN = 0;   // a new build-up must rise again
            } else if (building) {
                buildKickAvg = buildKickN == 0 ? kickE : buildKickAvg * 0.7 + kickE * 0.3;
                if (buildKickN > 0 && since > buildIvMax) buildIvMax = since;   // not the gap before the build-up
                buildKickN++;
            }
        }
        if (buildDrop) breakdownDrop = false;
        bool energyDrop = !breakdownDrop && !buildDrop && energySteps >= DROP_ENERGY_SETTLE && grooveKicks >= DROP_MIN_GROOVE_KICKS && strongKick &&
                          ratio > DROP_ENERGY_RATIO && (!anyDrop || now - lastDropMs >= DROP_ENERGY_LOCKOUT_MS);
        if (!breakdownDrop && !energyDrop && !buildDrop) return false;
        DBGD("X %6u DROP (%s), kick %.0f / avg %.0f, ratio %.2f\n", now,
             breakdownDrop ? "breakdown" : buildDrop ? "build-up" : "energy", kickE, dropKickAvg, ratio);
        anyDrop = true;
        lastDropMs = now;
        return true;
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
            acSZero = n >= SHORT_N + 2 * LAG_MAX ? acAt(x + n - SHORT_N, SHORT_N, 0) : 0;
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
            if (acSZero > 0) acS[l] = acAt(x + n - SHORT_N, SHORT_N, l);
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
        // Stability of the estimate (see STABLE_N)
        if (conf >= STABLE_CONF && bpm >= 70 && bpm <= 180 && stableCand > 0 &&
            fabs(cand - stableCand) < 0.02 * stableCand) {
            stableCount++;
            stableCand += (cand - stableCand) * 0.2;
        } else {
            stableCand = conf >= STABLE_CONF ? cand : 0;
            stableCount = 0;
        }
        // … and only while kicks play on that tempo's grid or BTrack has held that tempo for a
        // while: music without a steady rhythm and low rumble can hold an estimate as well,
        // but their "kicks" are stray
        double gridT;
        bool stable = stableCount >= (rhythmLost && !sure ? STABLE_RESTART_N : STABLE_N) &&
                      (kickGridOf(stableCand, now, gridT) || btConfirms(stableCand, now));
        if (sure) {
            // No rhythm any more: the estimate jumps around and no longer fits the clock. After
            // a groove (kicks marked the beats) that is a breakdown: the clock runs on (stop rules)
            if (kicksMarkBeat()) { clockGrooveMs = now; clockGroove = true; }
            // confirmed by a clear estimate at the clock's tempo, or by kicks on the beats
            if ((conf >= TEMPO_SURE && sameTempo(cand, period)) || (stable && sameTempo(stableCand, period)) ||
                kicksOnBeats(2))
                rhythmMs = now;
            bool groove = clockGroove && now - clockGrooveMs < NO_KICK_STOP_MS;
            if (!groove && now - rhythmMs > RHYTHM_LOST_MS) {
                DBGD("S %6u stop clock: no rhythm for %u ms\n", now, now - rhythmMs);
                sure = false;
                sureCount = 0;
                candPeriod = 0;
                rhythmLost = true;
                clearBeatKicks();
                return;
            }
        }
        if (bpm < 70 || bpm > 180) return;

        if (!sure) {
            sureCount = conf > TEMPO_SURE ? sureCount + 1 : 0;
            if (sureCount >= (rhythmLost ? RESTART_SURE : 3) && kicksSeen >= 4) startClock(cand, now);
            else if (stable && kicksSeen >= 4) startClock(stableCand, now);
            return;
        }
        if (fastSwitch(now)) return;
        checkPhase(now);
        if (now - fastMs < FAST_HOLD_MS && fastMs > 0) { candPeriod = 0; return; }   // window still holds the old song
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

    // Short window: a clear tempo other than the clock's, and the clock's tempo no longer in it
    // (the next song), while kicks play → switch right away, phase from the new song only
    bool fastSwitch(uint32_t now) {
        if (acSZero <= 0) { fastN = 0; return false; }
        int sb = -1;
        float ss[LAG_MAX + 2];
        for (int l = LAG_MIN; l <= LAG_MAX; l++) {
            ss[l] = (acS[l] + 0.5f * acS[2 * l]) * lagWeight[l];
            if (sb < 0 || ss[l] > ss[sb]) sb = l;
        }
        double lag = sb;
        if (sb > LAG_MIN && sb < LAG_MAX) {
            double a = ss[sb - 1], b = ss[sb], c = ss[sb + 1], den = a - 2 * b + c;
            if (den < 0) lag = sb + 0.5 * (a - c) / den;
        }
        double sCand = lag * STEP_MS;
        float sConf = fmaxf(acS[sb], acS[2 * sb]) / acSZero;
        // the clock's tempo in the short window (beat or bar level, also half time; ±1 lag)
        float oldFit = 0, oldLong = 0;   // … and in the long window
        static const double mult[2] = {1.0, 0.5};
        for (double f : mult) {
            int cl = (int)lround(period * f / STEP_MS);
            for (int l = cl - 1; l <= cl + 1; l++)
                if (l >= LAG_MIN && l <= LAG_MAX + 1) {
                    oldFit = fmaxf(oldFit, fmaxf(acS[l], acS[2 * l]) / acSZero);
                    oldLong = fmaxf(oldLong, fmaxf(acBuf[l], acBuf[2 * l]) / acZero);
                }
        }
        bool differs = sConf >= FAST_CONF && oldFit < FAST_OLD_FIT * sConf && !sameTempo(sCand, period) &&
                       60000.0 / sCand >= 70 && 60000.0 / sCand <= 180 &&
                       (recentKicksOnGrid(sCand, now) || (60000.0 / sCand < 90 && recentKicksOnGrid(sCand / 2, now)));
        if (!differs) { fastN = 0; return false; }
        // the same tempo, also at half/double time (the estimate flips between them); keep
        // the one nearer 120 BPM
        bool same = false;
        static const double mul[3] = {1.0, 2.0, 0.5};
        for (double m : mul)
            if (fastN > 0 && fabs(sCand * m - fastCand) < 0.03 * fastCand) same = true;
        if (same) {
            fastN++;
            if (fabs(log2(60000.0 / sCand / 120)) < fabs(log2(60000.0 / fastCand / 120))) fastCand = sCand;
        } else { fastCand = sCand; fastN = 1; }
        DBG("F %6u short cand %.1f conf %.2f old fit %.2f long %.2f n %d\n", now, 60000 / sCand, sConf, oldFit, oldLong, fastN);
        if (fastN < FAST_N) return false;
        DBGD("K %6u fast switch %.1f -> %.1f\n", now, 60000 / period, 60000 / fastCand);
        period = fastCand;
        refPeriod = fastCand;
        candPeriod = 0;
        fastN = 0;
        fastMs = now;
        // phase: the beat position most of the recent kicks sit on (1+3, four on the floor),
        // else the onset comb over the new song only
        double nb = 0;
        if (!recentKickPhase(period, now, nb)) nb = combPhase(now, SHORT_N);
        while (nb <= now - BEAT_LEAD_MS) nb += period;
        while (lastBeatOut >= 0 && nb - lastBeatOut < 0.5 * period) nb += period;
        nextBeat = nb;
        return true;
    }

    // All kicks of the last FAST_KICK_MS (≥ 2) on one eighth-note grid of beat length p
    // (±KICK_GRID_TOL): the new song's kicks confirm its tempo (syncopated kicks don't, the
    // slow path stays)
    bool recentKicksOnGrid(double p, uint32_t now) {
        double win = FAST_KICK_MS, last = lastKickMs - KICK_REPORT_MS;
        if (!anyKick || now - lastKickMs > 1500) return false;
        int n = 0;
        for (int i = 0; i < kickRingN; i++) {
            double t = kickRing[i];
            if (now - t > win) continue;
            double d = fmod(last - t, p / 2);
            if (d > KICK_GRID_TOL && p / 2 - d > KICK_GRID_TOL) return false;
            n++;
        }
        return n >= 2;
    }

    // Beat position of the kicks of the last FAST_KICK_MS on beat length p: the one most of
    // them share (±KICK_GRID_TOL), at least 2; t = the latest kick there
    bool recentKickPhase(double p, uint32_t now, double &t) {
        int bestN = 0;
        t = -1e9;
        for (int i = 0; i < kickRingN; i++) {
            if (now - kickRing[i] > FAST_KICK_MS) continue;
            int n = 0;
            for (int j = 0; j < kickRingN; j++) {
                if (now - kickRing[j] > FAST_KICK_MS) continue;
                double d = fmod(fabs(kickRing[j] - kickRing[i]), p);
                if (d < KICK_GRID_TOL || p - d < KICK_GRID_TOL) n++;
            }
            if (n > bestN || (n == bestN && kickRing[i] > t)) { bestN = n; t = kickRing[i]; }
        }
        return bestN >= 2;
    }

    // Clock start (or tempo switch): phase from the most recent strong onset/kick
    void startClock(double p, uint32_t now) {
        sure = true;
        period = p;
        refPeriod = p;
        candPeriod = 0;
        rhythmMs = now;
        clockGroove = false;
        rhythmLost = false;
        alignToLastPeak(now);
    }

    // Phase: the last kick (kicks sit on the beat); without a recent kick the strongest of
    // the recent onset peaks (off-beat hats/bass are weaker than the beat)
    // Phase from the onset curve: the step offset whose comb (one tooth per period over the
    // last ≤ 8 periods) collects the most onset. Robust against off-beat kicks and hats.
    // Without enough history: the last kick, else the strongest recent peak.
    double combPhase(uint32_t now, int maxN = ONSET_LEN) {
        int n = stepNo < maxN ? (int)stepNo : maxN;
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
    void alignToKick(uint32_t now) { alignTo(lastKickMs - KICK_REPORT_MS, now); }

    // Phase from a beat at true time t
    void alignTo(double t, uint32_t now) {
        double nb = t;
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

    // Kicks on at least 6 of the last 8 clock beats: they mark the beat (four on the floor)
    bool kicksMarkBeat() {
        if (beatKickN < 8) return false;
        int n = 0;
        for (int i = 1; i <= 8; i++) n += beatKick[(beatKickPos - i + GROOVE_BEATS) % GROOVE_BEATS];
        return n >= 6;
    }

    // A kick near the beat while kicks mark the beat: it sets the phase (the onset curve of a
    // real mix can peak ~35 ms after the kick: long bass attacks, off-beat elements)
    void onKick(double t) {
        if (!sure || !kicksMarkBeat() || btLocked((uint32_t)t)) return;
        double e = gridError(t);
        if (fabs(e) > KICK_PHASE_WIN) return;   // a bass note a 16th away must not pull
        nextBeat += KICK_PHASE_GAIN * e;
        period += FREQ_GAIN * e;
        period = fmin(fmax(period, refPeriod * 0.98), refPeriod * 1.02);
    }

    // Kicks on at least n of the last 8 clock beats (false while fewer than 8 were checked)
    bool kicksOnBeats(int n) {
        if (beatKickN < 8) return false;
        int c = 0;
        for (int i = 1; i <= 8; i++) c += beatKick[(beatKickPos - i + GROOVE_BEATS) % GROOVE_BEATS];
        return c >= n;
    }

    // Kicks on at least 2 of the last 8 clock beats (rock, pop, 1+3 too; not in a breakdown)
    bool kicksOnGrid() {
        if (beatKickN < 8) return true;
        int n = 0;
        for (int i = 1; i <= 8; i++) n += beatKick[(beatKickPos - i + GROOVE_BEATS) % GROOVE_BEATS];
        return n >= 2;
    }

    // Offset of t from the nearest beat of the clock (−period/2 … +period/2)
    double gridError(double t) {
        double e = fmod(t - nextBeat, period);
        if (e > period / 2) e -= period;
        if (e < -period / 2) e += period;
        return e;
    }

    // Re-acquire: while regular kicks play, the comb over the onset curve must agree with the
    // clock's phase. If it points elsewhere for PHASE_LOST_MS (next song, crossfade, the clock
    // slipped half a beat), the clock jumps to it. The phase loop alone only sees ±PHASE_WIN.
    // Kicks on a common beat grid: of the last KICK_RING kicks, at least KICK_GRID_MIN lie on
    // one grid of the clock's period (±KICK_GRID_TOL). Bass notes counted as kicks in between
    // don't matter. t = time of the latest kick on that grid. Real tracks: the onset comb can
    // sit ~150 ms off the kicks for half a minute, so the kicks decide.
    bool kickGrid(uint32_t now, double &t) { return kickGridOf(period, now, t); }

    // BTrack has held a tempo (×1, ×2, ×½ of p) for BT_TEMPO_MS while kicks play (BTrack
    // finds a tempo in any music; the kicks show there is a groove)
    bool btConfirms(double p, uint32_t now) {
        return btPeriod > 0 && now - btPeriodSince >= BT_TEMPO_MS && sameTempo(btPeriod, p) &&
               anyKick && now - lastKickMs < 2000;
    }

    // BTrack runs at the clock's tempo: it sets the phase, our kick/onset pulls pause
    bool btLocked(uint32_t now) { return btLock && now - btLockMs < 3 * period; }

    // A BTrack beat at true time t: pull the clock's phase towards it; if it stays far off
    // (the clock sits on the off-beat, the next song), jump
    void onBTrackBeat(double t, uint32_t now) {
        double bp = bt.beatPeriodSteps() * STEP_MS;
        if (btPeriod == 0 || fabs(bp - btPeriod) > 0.04 * btPeriod) btPeriodSince = now;
        btPeriod = bp;
        if (!sure || !sameTempo(bp, period)) { btOffN = 0; return; }
        btLock = true;
        btLockMs = now;
        // Breakdown (no kick for a while): the clock runs free, BTrack's tempo is rounded to
        // whole steps and would drag it off
        if (!anyKick || now - lastKickMs > DROP_BREAK_MIN_MS) { btOffN = 0; return; }
        double e = gridError(t);
        if (fabs(e) <= BT_PHASE_WIN * period) {
            nextBeat += BT_PHASE_GAIN * e;   // phase only: its tempo is rounded to whole steps
            btOffN = 0;
            return;
        }
        if (bp < 0.75 * period) return;   // double time: every other BTrack beat is off-beat
        if (fabs(e) < BT_JUMP_MIN * period) { btOffN = 0; return; }
        if (btOffN > 0 && fabs(e - btOffE) < 0.1 * period) btOffN++; else btOffN = 1;
        btOffE = e;
        if (btOffN >= BT_JUMP_N) {
            DBGD("R %6u re-acquire phase (btrack), off by %.0f ms\n", now, e);
            alignTo(t, now);
            btOffN = 0;
        }
    }

    // The same for any beat length p (also before the clock runs)
    bool kickGridOf(double p, uint32_t now, double &t) {
        if (kickRingN < KICK_RING || now - lastKickMs > 2 * p) return false;
        int bestN = 0, bestI = -1;
        for (int i = 0; i < KICK_RING; i++) {
            int n = 0;
            for (int j = 0; j < KICK_RING; j++) {
                double d = fmod(kickRing[j] - kickRing[i], p);
                if (d < 0) d += p;
                if (d < KICK_GRID_TOL || p - d < KICK_GRID_TOL) n++;
            }
            // ties: the latest kick
            if (n > bestN || (n == bestN && kickRing[i] > kickRing[bestI])) { bestN = n; bestI = i; }
        }
        if (bestN < KICK_GRID_MIN) return false;
        t = kickRing[bestI];
        return true;
    }

    // Beat length from the kicks on the grid through t: straight line through (beat number,
    // kick time). Needs kicks spread over ≥ 4 beats. 0 = no estimate.
    double kickGridPeriod(double t) {
        double sn = 0, sk = 0, snn = 0, snk = 0;
        int m = 0, nMin = 0, nMax = 0;
        for (int j = 0; j < KICK_RING; j++) {
            double rel = kickRing[j] - t;
            int nb = (int)lround(rel / period);
            if (fabs(rel - nb * period) >= KICK_GRID_TOL) continue;
            sn += nb; sk += rel; snn += (double)nb * nb; snk += nb * rel;
            if (m == 0 || nb < nMin) nMin = nb;
            if (m == 0 || nb > nMax) nMax = nb;
            m++;
        }
        if (m < KICK_GRID_MIN || nMax - nMin < 4) return 0;
        double den = m * snn - sn * sn;
        return den > 0 ? (m * snk - sn * sk) / den : 0;
    }

    void checkPhase(uint32_t now) {
        double kt;
        if (!steadyKicks(now) && !kickGrid(now, kt)) { phaseOffSince = 0; return; }
        double kickT;
        bool kickAnchor = kickGrid(now, kickT);
        if (kickAnchor) {
            // The kicks give the beat length precisely (the clock may have run free through a
            // breakdown at a slightly different tempo; the phase loop alone pulls it over slowly)
            double kp = kickGridPeriod(kickT);
            if (kp > 0 && fabs(kp - period) < 0.04 * period) {
                period += 0.5 * (kp - period);
                refPeriod = kp;
            }
        }
        if (btLocked(now)) { phaseOffSince = 0; return; }   // BTrack sets the phase
        double e = gridError(kickAnchor ? kickT : combPhase(now));
        if (fabs(e) <= PHASE_WIN * period) { phaseOffSince = 0; return; }
        if (phaseOffSince == 0) phaseOffSince = now;
        else if (now - phaseOffSince >= PHASE_LOST_MS) {
            DBGD("R %6u re-acquire phase (%s), off by %.0f ms\n", now, kickAnchor ? "kicks" : "comb", e);
            if (kickAnchor) alignTo(kickT, now); else alignToLastPeak(now);
            phaseOffSince = 0;
        }
    }

    // An onset peak near an expected beat pulls the clock (sanft)
    void onPeak(double t, float v) {
        if (!sure || btLocked((uint32_t)t)) return;
        double cands[2] = {nextBeat, nextBeat - period};
        for (double c : cands) {
            double e = t - c;
            if (fabs(e) < PHASE_WIN * period) {
                float w = onsetRef > 0 ? fminf(1.0f, v / onsetRef) : 1.0f;
                // without kicks on the beats (breakdown) the clock mostly keeps its phase
                if (kicksMarkBeat()) return;   // the kicks set the phase (onKick)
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
    bool btBeat = s.bt.process(o);
    s.pickPeak(o, now);

    s.trackBuildUp(in.hihatRaw, in.hihatGate, now);
    // Energy (short/long) for the drop's energy path
    double e = 0;
    for (int i = ENERGY_FROM; i <= ENERGY_TO; i++) e += in.mag[i];
    s.energyShort = s.energyShort * 0.84 + e * 0.16;
    s.energyLong = s.energyLong * 0.995 + e * 0.005;
    if (s.energySteps < DROP_ENERGY_SETTLE) s.energySteps++;

    // Drop: the kick of the previous step, with its strength now known
    if (s.dropEval) {
        s.dropEval = false;
        out.drop = s.checkDrop(s.dropKickMs, s.dropPrevKick, s.dropHadPrev, fmax(s.dropKickE, in.kickRaw));
    }

    // Kicks
    uint32_t prevKick = s.lastKickMs;
    bool hadPrev = s.anyKick;
    out.kick = s.detectKick(in, now);
    if (out.kick) {
        s.kicksSeen++;
        s.kickRing[s.kickRingPos] = now - KICK_REPORT_MS;
        s.kickRingPos = (s.kickRingPos + 1) % KICK_RING;
        if (s.kickRingN < KICK_RING) s.kickRingN++;
        bool onGrid = s.onBeat(now - KICK_REPORT_MS);
        s.onKick(now - KICK_REPORT_MS);
        s.kickTempo(now, prevKick, hadPrev);
        s.kickRun(now, prevKick, hadPrev);
        s.armDrop(now, prevKick, hadPrev, in.kickRaw);
        if (!s.sure)
            DBGD("b %6u kick before sure, e %.0f, kickBpm %.0f rhythm %d\n", now, in.kickRaw, s.kickBpm, s.kickRhythm);
        if (s.sure)
            DBGD("k %6u off %+4.0f ms (P %.0f) grid %d steady %d e %.0f\n", now,
                 s.gridError(now - KICK_REPORT_MS), s.period, onGrid, s.steadyKicks(now), in.kickRaw);
        if (onGrid || s.steadyKicks(now)) {   // kicks on the beat lock the clock's phase loop
            s.lastGridKickMs = now;
            s.anyGridKick = true;
        }
    }

    // Stop rules: silence (all bands below the gates) or a breakdown that is too long
    bool quiet = in.kickRaw < in.kickGate && in.snareRaw < in.snareGate && in.hihatRaw < in.hihatGate;
    if (quiet) s.energySteps = 0;   // after silence the long energy average starts over
    if (quiet && !s.silent) { s.silent = true; s.silentSince = now; }
    if (!quiet) s.silent = false;
    bool rhythm = s.sure || s.kickBpm > 0;
    if (rhythm && ((s.silent && now - s.silentSince >= SILENCE_STOP_MS) ||
                   (s.anyKick && now - s.lastKickMs >= NO_KICK_STOP_MS))) {
        DBGD("S %6u stop: %s\n", now, s.silent ? "silence" : "30 s without kick");
        s.reset();
        return out;
    }

    s.estimateTempo(now);
    if (btBeat) {
        DBG("Q %6u btrack beat bpm %.1f off %+.0f\n", now, s.bt.tempoBpm(), s.sure ? s.gridError(now - BT_DELAY_MS) : 0.0);
        s.onBTrackBeat(now - BT_DELAY_MS, now);
    }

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
    s.checkBeatKick(now);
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
