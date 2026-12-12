#pragma once
// Window + FFT + magnitude for the audio analysis.
// Device: esp-dsp (src/fft_mag.cpp). PC tests: reference FFT (tools/host_fft.cpp).
// Scale as with the former arduinoFFT: Hamming window, |X| without normalization,
// so the calibrated thresholds (gate*/ref*) stay valid.
#define FFT_N   1024
#define FFT_HOP 512     // one analysis step every 512 samples (11.6 ms at 44.1 kHz)

bool fftMagInit();                                // window + tables (once); false: no memory
// Input buffer (FFT_N floats): fill with the samples (DC removed), then call fftMagnitude().
// Lies inside the FFT work buffer → no extra copy in RAM.
float *fftInput();
void fftMagnitude(float *mag);                    // fftInput() → mag[FFT_N/2]
