#include "cw_decoder.h"
#include "keyer/morse_table.h"
#include <math.h>

namespace cw {

namespace {
constexpr float kMinDitMs      = 35.0f;   // ~34 WPM max
constexpr float kMaxDitMs      = 150.0f;  // ~8 WPM min
constexpr float kMinToneAbs    = 0.045f;  // Squelch floor to reject idle room hum
constexpr float kMinMarkGlitch = 24.0f;   // Reject QRN/hum clicks shorter than 24 ms
}  // namespace

CwDecoder::CwDecoder(uint32_t sampleRate)
    : sampleRate_(sampleRate), goertzel_(sampleRate) {
    reset();
}

void CwDecoder::setSettings(const DecoderSettings& settings) {
    settings_ = settings;
    goertzel_.setAutoPitch(settings.autoPitch);
    goertzel_.setTargetFrequency(settings.targetPitchHz);
}

void CwDecoder::setRxCharCallback(RxCharCallback cb, void* userCtx) {
    rxCb_  = cb;
    rxCtx_ = userCtx;
}

void CwDecoder::reset() {
    toneActive_       = false;
    debounceCnt_      = 0;
    stateDurMs_       = 0.0f;
    symbolLen_        = 0;
    symbolBuf_[0]     = '\0';
    wordSpaceEmitted_ = true;
    status_.micRunning   = false;
    status_.toneDetected = false;
    status_.micLevel     = 0;
    status_.signalLevel  = 0;
}

void CwDecoder::emitText(const char* s) {
    if (!rxCb_ || !s) return;
    while (*s) {
        rxCb_(*s++, rxCtx_);
    }
}

void CwDecoder::flushSymbol() {
    if (symbolLen_ == 0) return;
    symbolBuf_[symbolLen_] = '\0';

    const char* decoded = decodeMorseToString(symbolBuf_);
    if (decoded != nullptr) {
        emitText(decoded);
        wordSpaceEmitted_ = false;
    } else {
        emitText("?");
        wordSpaceEmitted_ = false;
    }

    symbolLen_ = 0;
    symbolBuf_[0] = '\0';
}

void CwDecoder::handleMarkEnd(float markMs) {
    if (markMs < kMinMarkGlitch) {
        return;  // Short static click
    }

    bool isDah = (markMs >= ditMs_ * 2.0f);
    if (symbolLen_ + 1 < sizeof(symbolBuf_)) {
        symbolBuf_[symbolLen_++] = isDah ? '-' : '.';
        symbolBuf_[symbolLen_]   = '\0';
    }

    // Smoothly adapt dit duration (ignore extreme outliers like tuning carriers)
    if (!isDah && markMs >= kMinDitMs && markMs <= kMaxDitMs) {
        ditMs_ = 0.80f * ditMs_ + 0.20f * markMs;
    } else if (isDah && markMs <= kMaxDitMs * 4.5f) {
        float estDit = markMs / 3.0f;
        if (estDit >= kMinDitMs && estDit <= kMaxDitMs) {
            ditMs_ = 0.85f * ditMs_ + 0.15f * estDit;
        }
    }

    if (ditMs_ < kMinDitMs) ditMs_ = kMinDitMs;
    if (ditMs_ > kMaxDitMs) ditMs_ = kMaxDitMs;

    float wpm = 1200.0f / ditMs_;
    status_.estimatedWpm = static_cast<uint8_t>(lroundf(wpm));
}

void CwDecoder::processFrame(const int16_t* samples, size_t count) {
    if (!settings_.enabled || !samples || count == 0) {
        return;
    }

    const float frameMs = (static_cast<float>(count) * 1000.0f) / static_cast<float>(sampleRate_);

    // Compute raw audio peak-to-average amplitude for live Mic VU indicator
    int32_t sumRaw = 0;
    for (size_t i = 0; i < count; ++i) sumRaw += samples[i];
    int32_t meanRaw = sumRaw / static_cast<int32_t>(count);
    int32_t peakAbs = 0;
    for (size_t i = 0; i < count; ++i) {
        int32_t a = samples[i] - meanRaw;
        if (a < 0) a = -a;
        if (a > peakAbs) peakAbs = a;
    }
    // Map peak amplitude (0..16000) -> 0..100 VU meter
    int32_t vu = (peakAbs * 100) / 12000;
    if (vu > 100) vu = 100;
    status_.micLevel = static_cast<uint8_t>(vu);

    const GoertzelResult g = goertzel_.processFrame(samples, count);
    const float mag = g.toneAmp;

    // Spectral purity gate: real CW is a narrowband sine wave (high purity);
    // voice, claps, and broadband static spread energy across all frequencies (low purity).
    const bool pureOn  = (g.purity >= 0.48f);
    const bool pureOff = (g.purity >= 0.22f);

    // User-adjustable squelch floor (1..9 -> 0.008 .. 0.072; default 3 -> 0.020)
    uint8_t sq = settings_.squelch;
    if (sq < 1) sq = 1;
    if (sq > 9) sq = 9;
    const float minToneAbs = 0.004f + static_cast<float>(sq) * 0.0055f;

    // Track noise floor (fast drop, slow rise)
    if (mag < noiseFloor_) {
        noiseFloor_ = 0.85f * noiseFloor_ + 0.15f * mag;
    } else if (!pureOn) {
        noiseFloor_ = 0.992f * noiseFloor_ + 0.008f * mag;
    } else {
        noiseFloor_ = 0.997f * noiseFloor_ + 0.003f * mag;
    }

    // Track signal peak only on spectrally-pure CW tones above squelch floor
    if (pureOn && mag > minToneAbs && mag > signalPeak_) {
        signalPeak_ = 0.60f * signalPeak_ + 0.40f * mag;
    } else {
        signalPeak_ = 0.995f * signalPeak_ + 0.005f * mag;
    }
    if (signalPeak_ < noiseFloor_ + minToneAbs) {
        signalPeak_ = noiseFloor_ + minToneAbs;
    }

    // Hysteresis thresholds + SNR ratio guard (must be >= 2.0x noise floor to open)
    float span      = signalPeak_ - noiseFloor_;
    float onThresh  = noiseFloor_ + span * 0.45f;
    float offThresh = noiseFloor_ + span * 0.22f;
    float snrFloor  = noiseFloor_ * 2.0f;
    if (onThresh < minToneAbs) onThresh = minToneAbs;
    if (onThresh < snrFloor)   onThresh = snrFloor;
    if (offThresh < minToneAbs * 0.5f) offThresh = minToneAbs * 0.5f;

    bool rawTone = toneActive_ ? (mag >= offThresh && pureOff)
                               : (mag >= onThresh && pureOn);

    // 2-frame (12 ms) debounce to prevent reverb dropouts or single-frame noise blips
    bool newTone = toneActive_;
    if (rawTone != toneActive_) {
        debounceCnt_++;
        if (debounceCnt_ >= 2) {
            newTone = rawTone;
            debounceCnt_ = 0;
        }
    } else {
        debounceCnt_ = 0;
    }

    // Update UI status telemetry
    status_.detectedHz   = goertzel_.detectedHz();
    status_.toneDetected = newTone;
    float norm = (mag - noiseFloor_) / (span + 0.0001f);
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    status_.signalLevel = static_cast<uint8_t>(norm * 100.0f);

    // Envelope state machine (credit the 2 debounce frames to the new state,
    // subtracting the 1 pending frame from the state that just ended)
    if (newTone != toneActive_) {
        float endedDurMs = stateDurMs_ - frameMs;
        if (endedDurMs < 0.0f) endedDurMs = 0.0f;
        if (toneActive_) {
            // Mark -> Space transition
            handleMarkEnd(endedDurMs);
        }
        toneActive_ = newTone;
        stateDurMs_ = frameMs * 2.0f;
    } else {
        stateDurMs_ += frameMs;
    }

    // Check space durations while tone is off
    if (!toneActive_) {
        // Character gap (~2.3 dits)
        if (symbolLen_ > 0 && stateDurMs_ >= ditMs_ * 2.3f) {
            flushSymbol();
        }
        // Word gap (~5.5 dits)
        if (symbolLen_ == 0 && !wordSpaceEmitted_ && stateDurMs_ >= ditMs_ * 5.5f) {
            emitText(" ");
            wordSpaceEmitted_ = true;
        }
    }
}

}  // namespace cw
