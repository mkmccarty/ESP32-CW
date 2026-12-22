#pragma once

#include <stdint.h>
#include <stddef.h>

namespace cw {

struct GoertzelResult {
    float    toneAmp  = 0.0f;   // Hann-windowed tone amplitude (0..1)
    float    frameRms = 0.0f;   // Wideband AC RMS of the frame (0..1)
    float    purity   = 0.0f;   // Narrowband spectral purity (0..1; ~0.9+ for pure CW tone)
    uint16_t freqHz   = 700;    // Active / locked frequency
};

// Hann-windowed Goertzel single-frequency & multi-bin CW tone detector
// with wideband spectral purity ratio to reject voice, claps, and QRN.
class GoertzelDetector {
public:
    static constexpr size_t kScanBins   = 9;
    static constexpr size_t kMaxWinSize = 64;

    explicit GoertzelDetector(uint32_t sampleRate = 8000);

    void setTargetFrequency(uint16_t freqHz);
    uint16_t targetFrequency() const { return targetHz_; }

    void setAutoPitch(bool enabled) { autoPitch_ = enabled; }
    bool autoPitch() const { return autoPitch_; }

    // Processes one PCM frame (removes DC offset, applies Hann window)
    // and returns tone amplitude, wideband RMS, and spectral purity.
    GoertzelResult processFrame(const int16_t* samples, size_t count);

    uint16_t detectedHz() const { return detectedHz_; }

private:
    static float computeCoeff(uint32_t sampleRate, float freqHz);
    void ensureWindow(size_t count);
    float evalBin(const float* windowed, size_t count, float coeff) const;

    uint32_t sampleRate_  = 8000;
    uint16_t targetHz_    = 700;
    uint16_t detectedHz_  = 700;
    bool     autoPitch_   = true;
    float    targetCoeff_ = 0.0f;

    uint16_t scanFreqs_[kScanBins]  = {};
    float    scanCoeffs_[kScanBins] = {};
    float    scanSmooth_[kScanBins] = {};

    size_t   winLen_ = 0;
    float    hannWin_[kMaxWinSize] = {};
    float    winGain_ = 1.0f;
};

}  // namespace cw
