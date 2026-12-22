#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "decoder/goertzel.h"

namespace cw {

using RxCharCallback = void (*)(char c, void* userCtx);

// Adaptive-threshold, adaptive-WPM Morse audio decoder.
class CwDecoder {
public:
    explicit CwDecoder(uint32_t sampleRate = kAudioSampleRate);

    void setSettings(const DecoderSettings& settings);
    const DecoderSettings& settings() const { return settings_; }

    void setRxCharCallback(RxCharCallback cb, void* userCtx = nullptr);

    // Resets envelope & timing state (call after TX -> RX transition)
    void reset();

    // Feed a frame of mono 16-bit PCM samples (e.g., 48 samples = 6 ms at 8 kHz)
    void processFrame(const int16_t* samples, size_t count);

    DecoderStatus status() const { return status_; }

private:
    void handleMarkEnd(float markMs);
    void flushSymbol();
    void emitText(const char* s);

    uint32_t         sampleRate_ = kAudioSampleRate;
    GoertzelDetector goertzel_;
    DecoderSettings  settings_;
    DecoderStatus    status_;

    // Adaptive envelope & noise floor trackers
    float   noiseFloor_  = 0.008f;
    float   signalPeak_  = 0.08f;
    bool    toneActive_  = false;
    uint8_t debounceCnt_ = 0;
    float   stateDurMs_  = 0.0f;

    // Adaptive WPM timing (dit duration in ms: 60 ms = 20 WPM)
    float ditMs_       = 60.0f;
    bool  wordSpaceEmitted_ = true;

    // Current Morse element buffer (e.g. "-.-.")
    char   symbolBuf_[12] = {};
    size_t symbolLen_     = 0;

    RxCharCallback rxCb_  = nullptr;
    void*          rxCtx_ = nullptr;
};

}  // namespace cw
