#include <Arduino.h>
#include <driver/i2s.h>
#include <driver/periph_ctrl.h>
#include <esp_system.h>
#include "state.h"
#include "audio.h"
#include "fft_mag.h"
#include "beat.h"
#include <new>

// ------------------------------------------------------------
// Audio / FFT setup
// ------------------------------------------------------------
// Window of 1024 samples, evaluated every 512 samples (11.6 ms) – overlapping windows
// give beats twice the time resolution. FFT via esp-dsp (fft_mag.cpp).
#define SAMPLE_COUNT FFT_N
#define SAMPLE_RATE 44100
static volatile float realSampleRate = SAMPLE_RATE;   // as set by the I2S driver (see setupI2S)

float audioSampleRate() { return realSampleRate; }

// float instead of double: the ESP32 computes float in hardware, double only in software
// (many times slower). Sums are still accumulated in double.
static float *vReal;   // magnitude spectrum of the current window (SAMPLE_COUNT/2, allocated at task start)

// ------------------------------------------------------------
// Micro beat detection logic with noise gate
// ------------------------------------------------------------
#define HISTORY_SIZE 64   // steps (~0.74 s at 11.6 ms)

struct BeatDetector {
    unsigned long lastHit = 0;
    double currentAvg = 0;

    bool detect(double energy, double multiplier, int minGap, double threshold) {
        if (energy < threshold) {
            currentAvg = (currentAvg * 0.95) + (energy * 0.05);
            return false;
        }

        currentAvg = (currentAvg * (HISTORY_SIZE - 1) + energy) / HISTORY_SIZE;
        bool isHit = (energy > currentAvg * multiplier) && (millis() - lastHit > minGap);

        if (isHit) {
            lastHit = millis();
            currentAvg *= 1.2; 
        }
        return isHit;
    }
};

BeatDetector snareDet, hihatDet;   // kicks, beats, tempo and drops: BeatTracker (beat.cpp)

unsigned long nextClockBeat = 0;   // Internal beat clock for tap tempo

// ------------------------------------------------------------
// Helper functions
// ------------------------------------------------------------

double bandEnergy(int startBin, int endBin) {
    double sum = 0;
    for (int i = startBin; i <= endBin; i++) sum += vReal[i];
    return sum;
}


// ------------------------------------------------------------
// Microphone calibration
// ------------------------------------------------------------
// Measured values: 0 = kick, 1 = snare, 2 = hi-hat, 3 = level
struct CalMeasure {
    double sum[4] = {0};
    double peak[4] = {0};
    int frames = 0;
    bool done = false;
};
static CalMeasure calSilence, calMusic;
static volatile int calPhase = 0;
static volatile unsigned long calEndMs = 0;
static unsigned long calDurationMs = 1;

void startCalibration(int phase, unsigned long durationMs) {
    CalMeasure &m = (phase == CAL_SILENCE) ? calSilence : calMusic;
    m = CalMeasure();
    calDurationMs = max(1UL, durationMs);
    calEndMs = millis() + durationMs;
    calPhase = phase;
}

void cancelCalibration() { calPhase = 0; }

// Called by the audio task for every frame
static void calibrationFrame(const double v[4]) {
    int phase = calPhase;
    if (!phase) return;
    CalMeasure &m = (phase == CAL_SILENCE) ? calSilence : calMusic;
    for (int i = 0; i < 4; i++) {
        m.sum[i] += v[i];
        if (v[i] > m.peak[i]) m.peak[i] = v[i];
    }
    m.frames++;
    if ((long)(millis() - calEndMs) >= 0) {
        m.done = m.frames > 0;
        calPhase = 0;
    }
}

void calibrationStatus(JsonObject o) {
    o["phase"]    = calPhase;
    long left     = (long)(calEndMs - millis());
    o["progress"] = calPhase ? constrain(100 - left * 100 / (long)calDurationMs, 0L, 100L) : 0;
    o["silence"]  = calSilence.done;
    o["music"]    = calMusic.done;
    o["calibrated"] = state.calibrated;
}

bool applyCalibration(String &message) {
    if (!calSilence.done && !calMusic.done) {
        message = "Bitte zuerst Stille und/oder Musik messen";
        return false;
    }
    double noisePeak[4], musicAvg[4], musicPeak[4];
    for (int i = 0; i < 4; i++) {
        noisePeak[i] = calSilence.done ? calSilence.peak[i] : 0;
        musicAvg[i]  = calMusic.done ? calMusic.sum[i] / calMusic.frames : 0;
        musicPeak[i] = calMusic.done ? calMusic.peak[i] : 0;
    }

    if (calSilence.done) {
        // Threshold just above the loudest noise – but below the music average
        double *gates[3] = {&state.gateKick, &state.gateSnare, &state.gateHihat};
        for (int i = 0; i < 3; i++) {
            double g = noisePeak[i] * 1.3;
            if (calMusic.done && g > musicAvg[i] * 0.8) g = (noisePeak[i] + musicAvg[i]) / 2;
            *gates[i] = g;
        }
    }
    if (calMusic.done) {
        // "Loud" = peaks of the music (for light organ and level display)
        state.refKick  = max(musicPeak[0], state.gateKick * 2 + 1);
        state.refSnare = max(musicPeak[1], state.gateSnare * 2 + 1);
        state.refHihat = max(musicPeak[2], state.gateHihat * 2 + 1);
        state.refLevel = max(1.0, musicAvg[3] * 2);   // average ≈ half scale
    }
    state.calibrated = true;
    state.audioThreshold = 100;   // 100 % = calibrated threshold
    markConfigDirty();

    message = String("Eingemessen") + (calSilence.done ? " (Stille" : " (") +
              (calSilence.done && calMusic.done ? " + " : "") + (calMusic.done ? "Musik)" : ")");
    return true;
}

// ------------------------------------------------------------
// Spectrum for the web UI: 16 logarithmically spaced bands (~43 Hz … ~16 kHz)
// Each band has its own slowly rising noise floor → 0 during silence
// ------------------------------------------------------------
#define SPECTRUM_BANDS 16
static void updateSpectrum() {
    static int edges[SPECTRUM_BANDS + 1];
    static float floorDb[SPECTRUM_BANDS];
    static bool init = false;
    if (!init) {
        for (int b = 0; b <= SPECTRUM_BANDS; b++) {
            edges[b] = (int)roundf(powf(372.0f, (float)b / SPECTRUM_BANDS)); // bin 1 … 372
        }
        for (int b = 1; b <= SPECTRUM_BANDS; b++) if (edges[b] <= edges[b - 1]) edges[b] = edges[b - 1] + 1;
        for (int b = 0; b < SPECTRUM_BANDS; b++) floorDb[b] = 200;
        init = true;
    }
    for (int b = 0; b < SPECTRUM_BANDS; b++) {
        double sum = 0;
        int n = 0;
        for (int i = edges[b]; i < edges[b + 1] && i < SAMPLE_COUNT / 2; i++) { sum += vReal[i]; n++; }
        float db = 20.0f * log10f((float)(sum / max(1, n)) + 1.0f);
        // Noise floor: drops immediately, rises slowly (~1 dB/s)
        if (db < floorDb[b]) floorDb[b] = db;
        else floorDb[b] += 0.01f;
        float v = (db - floorDb[b] - 3.0f) / 40.0f;   // 40 dB display range
        state.spectrum[b] = (uint8_t)(constrain(v, 0.0f, 1.0f) * 255);
    }
}

// A software restart does not reset the I2S unit: its DMA keeps writing microphone
// data into RAM – also while the bootloader is loading itself into that RAM. If the
// DMA buffers happened to lie there, the bootloader got corrupted and hung until its
// watchdog fired after 9 s (and a fresh firmware update was then rolled back).
// So: reset I2S (incl. DMA) before every restart.
static void stopI2SForRestart() {
    periph_module_reset(PERIPH_I2S0_MODULE);
}

bool setupI2S() {
    const i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 256,
        .use_apll = false
    };
    const i2s_pin_config_t pin_config = {
        .mck_io_num = I2S_PIN_NO_CHANGE,   // no master clock (left out it would be 0 → clock on GPIO 0)
        .bck_io_num = state.pins.micSck, .ws_io_num = state.pins.micWs,
        .data_out_num = I2S_PIN_NO_CHANGE, .data_in_num = state.pins.micSd
    };
    esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
    if (err == ESP_OK) err = i2s_set_pin(I2S_NUM_0, &pin_config);
    if (err != ESP_OK) {
        Serial.printf("Audio: Mikrofon (I2S) startet nicht (Fehler %d) – Pins prüfen\n", (int)err);
        return false;
    }
    esp_register_shutdown_handler(stopI2SForRestart);
    float clk = i2s_get_clk(I2S_NUM_0);   // the clock divider can't hit 44100 exactly
    if (clk > 1000) realSampleRate = clk;
    Serial.printf("Audio: Abtastrate %.1f Hz, Analyseschritt %.2f ms\n", clk, FFT_HOP * 1000.0 / realSampleRate);
    return true;
}

void taskAudio(void *pv) {
    bool i2sOk = setupI2S();
    size_t bytesRead = 0;
    bool fftOk = fftMagInit();
    vReal = (float *)malloc(SAMPLE_COUNT / 2 * sizeof(float));
    int32_t *ring = (int32_t *)calloc(SAMPLE_COUNT, sizeof(int32_t));   // last 1024 raw samples
    int32_t raw[FFT_HOP];
    unsigned long dropStartTime = 0;
    uint32_t stepClockBase = millis();   // step clock = base + stepClock ms
    double stepClock = 0;
    BeatTracker *tracker = new (std::nothrow) BeatTracker();   // on the heap at task start (free in update mode)
    if (!i2sOk) {
        // Light keeps running without music reaction (the task stays idle, see below)
        for (;;) vTaskDelay(portMAX_DELAY);
    }
    if (!fftOk || !vReal || !ring || !tracker || !tracker->ok()) {
        // Light keeps running without music reaction (manual effects, Art-Net, web)
        // (the task stays, idle: the system page reads its stack via loadStats.audioTask)
        Serial.println("Audio: zu wenig Speicher – Musik-Erkennung aus");
        for (;;) vTaskDelay(portMAX_DELAY);
    }

    for (;;) {
        // Only whole blocks: a short read would mix in the rest of the previous block
        if (i2s_read(I2S_NUM_0, raw, sizeof(raw), &bytesRead, portMAX_DELAY) != ESP_OK ||
            bytesRead != sizeof(raw)) {
            vTaskDelay(1);   // never spin if the driver keeps failing
            continue;
        }
        uint32_t t0 = micros(); // Measure compute time from here (waiting for the microphone doesn't count)
        memmove(ring, ring + FFT_HOP, (SAMPLE_COUNT - FFT_HOP) * sizeof(int32_t));
        memcpy(ring + SAMPLE_COUNT - FFT_HOP, raw, sizeof(raw));

        // Take over samples and determine the mean (DC offset of the microphone)
        float *samples = fftInput();
        double dc = 0;
        for (int i = 0; i < SAMPLE_COUNT; i++) {
            samples[i] = (float)(ring[i] >> 14);
            dc += samples[i];
        }
        dc /= SAMPLE_COUNT;

        // Remove DC offset: otherwise the Hamming window would "smear" it into
        // FFT bins 1-2 – exactly the kick band
        double currentLevel = 0;
        for (int i = 0; i < SAMPLE_COUNT; i++) {
            samples[i] -= dc;
            currentLevel += fabs(samples[i]);
        }
        currentLevel /= SAMPLE_COUNT; // Level over all samples (for the UI display)
        state.level = currentLevel;

        // Note: there is deliberately no gain stage. All thresholds (noise gate,
        // light organ, drop detection) work on the raw energies; the former
        // auto-gain amplification was divided out again anyway.

        fftMagnitude(vReal);

        // Compute raw frequency values (1 bin ≈ 43 Hz)
        double kRaw = bandEnergy(1, 2);      // ~43-86 Hz   kick
        double sRaw = bandEnergy(7, 15);     // ~300-650 Hz snare
        double hRaw = bandEnergy(180, 450);  // ~7.7-19 kHz hi-hat

        // --- IMPORTANT: write energy values into the global state ---
        // Only this way can effects.cpp (light organ) access them!
        state.kickEnergy  = kRaw;
        state.snareEnergy = sRaw;
        state.hihatEnergy = hRaw;

        // Calibration + spectrum
        double calValues[4] = {kRaw, sRaw, hRaw, currentLevel};
        calibrationFrame(calValues);
        updateSpectrum();

        // Beat detection with noise gate from the slider.
        // Calibrated: threshold = measured noise × slider % (100 = calibrated).
        // Otherwise as before (the old value is tiny compared to the energies).
        double gateScale = state.audioThreshold / 100.0;
        double gK = state.calibrated ? state.gateKick  * gateScale : state.audioThreshold;
        double gS = state.calibrated ? state.gateSnare * gateScale : state.audioThreshold * 0.6;
        double gH = state.calibrated ? state.gateHihat * gateScale : state.audioThreshold * 0.3;
        bool isSnare = snareDet.detect(sRaw, 1.3, 140, gS);
        if (isSnare) state.snareCount++;   // for the snare flash
        hihatDet.detect(hRaw, 1.5, 70, gH);

        // Kicks, beat clock, tempo and drops (beat.cpp)
        BeatInput in;
        in.mag = vReal;
        // Time from the step counter (exactly 512 samples per step), slowly pulled to millis():
        // after a WiFi spike the backlogged steps keep their real spacing
        {
            uint32_t ms = millis();
            stepClock += FFT_HOP * 1000.0 / SAMPLE_RATE;
            double off = (int32_t)(ms - stepClockBase) - stepClock;
            if (fabs(off) > 200) { stepClockBase = ms; stepClock = 0; }   // start / long stall
            else stepClock += 0.01 * off;
        }
        in.nowMs = stepClockBase + (uint32_t)lround(stepClock);
        in.kickRaw = kRaw; in.snareRaw = sRaw; in.hihatRaw = hRaw;
        in.kickGate = gK; in.snareGate = gS; in.hihatGate = gH;
        BeatOutput out = tracker->process(in);

        if (out.kick) {
            state.audioKickCount++;          // real kicks from the music (for standby)
            state.lastAudioKickMs = millis();
        }
        // Tap tempo and sync slave take precedence (beats from the tap clock / the master)
        if (!state.bpmLocked && !state.syncReceiving) {
            if (out.beat) {
                state.beatStrength = out.strength;
                publishBeat(out.beatMs);   // true beat − BEAT_LEAD_MS: light comes on time
            }
            state.bpm = out.bpm;
        } else {
            state.beatStrength = 1.0f;
        }

        // Locked BPM (tap tempo): beats come from an internal clock – not while a sync master
        // sends its beats (they would be counted twice)
        if (state.bpmLocked && !state.syncReceiving && state.bpm >= 30) {
            unsigned long now = millis();
            unsigned long interval = (unsigned long)(60000.0f / state.bpm);
            unsigned long sync = state.clockSyncMs;
            if (sync) {
                // Tap = beat: count immediately and align the clock from here
                state.clockSyncMs = 0;
                publishBeat(sync);
                nextClockBeat = sync + interval;
            }
            if ((long)(now - nextClockBeat) >= 0) {
                publishBeat(now);
                nextClockBeat += interval;
                if ((long)(now - nextClockBeat) >= 0) nextClockBeat = now + interval; // was away too long
            }
        }

        if (out.drop && state.dropEnabled && !state.syncReceiving) {
            Serial.println(">>> DROP <<<");
            state.drop = true;
            dropStartTime = millis();
            state.dropStartMs = dropStartTime;
            state.dropCount++;   // effect task starts the configured drop reaction
        }
        if (state.drop && (millis() - dropStartTime > DROP_HOLD_MS)) {
            state.drop = false;
        }

        recordLoad(loadStats.audioUs, loadStats.audioMaxUs, micros() - t0);
        vTaskDelay(1);
    }
}
