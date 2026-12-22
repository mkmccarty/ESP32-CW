#include "goertzel.h"
#include <math.h>

namespace cw {

namespace {
constexpr float kTwoPi = 6.28318530717958647692f;
}  // namespace

GoertzelDetector::GoertzelDetector(uint32_t sampleRate) : sampleRate_(sampleRate) {
    // 9 bins covering standard ham CW audio passband: 450 Hz to 950 Hz (62 Hz steps)
    for (size_t i = 0; i < kScanBins; ++i) {
        scanFreqs_[i]  = static_cast<uint16_t>(450 + i * 62);
        scanCoeffs_[i] = computeCoeff(sampleRate_, static_cast<float>(scanFreqs_[i]));
        scanSmooth_[i] = 0.0f;
    }
    setTargetFrequency(700);
}

float GoertzelDetector::computeCoeff(uint32_t sampleRate, float freqHz) {
    float omega = (kTwoPi * freqHz) / static_cast<float>(sampleRate);
    return 2.0f * cosf(omega);
}

void GoertzelDetector::ensureWindow(size_t count) {
    if (count > kMaxWinSize) count = kMaxWinSize;
    if (count == winLen_ || count < 2) return;
    winLen_ = count;
    float sum = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        float w = 0.5f * (1.0f - cosf((kTwoPi * static_cast<float>(i)) / static_cast<float>(count - 1)));
        hannWin_[i] = w;
        sum += w;
    }
    // Coherent gain normalization: 2 / sum(hannWin) recovers exact sine peak amplitude
    winGain_ = (sum > 0.0f) ? (2.0f / sum) : (2.0f / static_cast<float>(count));
}

void GoertzelDetector::setTargetFrequency(uint16_t freqHz) {
    if (freqHz < 300) freqHz = 300;
    if (freqHz > 1200) freqHz = 1200;
    targetHz_    = freqHz;
    targetCoeff_ = computeCoeff(sampleRate_, static_cast<float>(freqHz));
    if (!autoPitch_) {
        detectedHz_ = targetHz_;
    }
}

float GoertzelDetector::evalBin(const float* windowed, size_t count, float coeff) const {
    float q0 = 0.0f;
    float q1 = 0.0f;
    float q2 = 0.0f;

    for (size_t i = 0; i < count; ++i) {
        q0 = coeff * q1 - q2 + windowed[i];
        q2 = q1;
        q1 = q0;
    }

    float power = q1 * q1 + q2 * q2 - q1 * q2 * coeff;
    if (power < 0.0f) power = 0.0f;
    return sqrtf(power) * winGain_;
}

GoertzelResult GoertzelDetector::processFrame(const int16_t* samples, size_t count) {
    GoertzelResult res;
    if (!samples || count == 0) return res;
    if (count > kMaxWinSize) count = kMaxWinSize;

    ensureWindow(count);

    // 1. Remove DC offset and compute wideband AC RMS + Hann-windowed samples
    float sum = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        sum += static_cast<float>(samples[i]);
    }
    float mean = sum / static_cast<float>(count);

    float windowed[kMaxWinSize];
    float sqSum = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        float x = (static_cast<float>(samples[i]) - mean) * (1.0f / 32768.0f);
        sqSum += x * x;
        windowed[i] = x * hannWin_[i];
    }
    res.frameRms = sqrtf(sqSum / static_cast<float>(count));

    // 2. Evaluate target bin or auto-pitch scan bank
    if (!autoPitch_) {
        detectedHz_ = targetHz_;
        res.toneAmp = evalBin(windowed, count, targetCoeff_);
    } else {
        size_t bestIdx = 0;
        float bestSmooth = -1.0f;
        float sumSmooth  = 0.0f;
        float binInst[kScanBins];

        for (size_t i = 0; i < kScanBins; ++i) {
            float mag = evalBin(windowed, count, scanCoeffs_[i]);
            binInst[i] = mag;
            if (mag > scanSmooth_[i]) {
                scanSmooth_[i] = 0.65f * scanSmooth_[i] + 0.35f * mag;
            } else {
                scanSmooth_[i] = 0.94f * scanSmooth_[i] + 0.06f * mag;
            }
            sumSmooth += scanSmooth_[i];
            if (scanSmooth_[i] > bestSmooth) {
                bestSmooth = scanSmooth_[i];
                bestIdx    = i;
            }
        }

        float avgSmooth = sumSmooth / static_cast<float>(kScanBins);
        if (bestSmooth > 0.025f && bestSmooth > avgSmooth * 1.45f) {
            detectedHz_  = scanFreqs_[bestIdx];
            targetCoeff_ = scanCoeffs_[bestIdx];
            res.toneAmp  = binInst[bestIdx];
        } else {
            res.toneAmp  = evalBin(windowed, count, targetCoeff_);
        }
    }

    res.freqHz = detectedHz_;
    // Spectral purity: ratio of narrowband sine peak to wideband equivalent peak (sqrt(2)*RMS)
    float widePeak = res.frameRms * 1.41421356f;
    if (widePeak > 0.001f) {
        float p = res.toneAmp / widePeak;
        if (p > 1.0f) p = 1.0f;
        res.purity = p;
    } else {
        res.purity = 0.0f;
    }
    return res;
}

}  // namespace cw
