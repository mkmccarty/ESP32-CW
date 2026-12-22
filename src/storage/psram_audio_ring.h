#pragma once

#include "storage/audio_ring.h"

namespace cw {

// In-memory circular PCM ring buffer.
// Uses ps_malloc() on ESP32-S3 with PSRAM (e.g., 6 MB = ~6.4 min at 8 kHz 16-bit),
// and standard malloc() in native host unit tests.
class PsramAudioRingBuffer : public IAudioRingBuffer {
public:
    PsramAudioRingBuffer(size_t capacityBytes, uint32_t sampleRate = kAudioSampleRate);
    ~PsramAudioRingBuffer() override;

    bool begin() override;
    void clear() override;
    void pushSamples(const int16_t* samples, size_t count) override;
    uint32_t bufferedSeconds() const override;
    uint32_t maxSeconds() const override;
    bool isPsramBackend() const override { return true; }
    bool isActive() const override { return buf_ != nullptr; }
    size_t exportPcm(uint32_t lookbackSec, PcmChunkCallback cb, void* userCtx) override;

private:
    int16_t* buf_             = nullptr;
    size_t   capacitySamples_ = 0;
    size_t   writePos_        = 0;
    size_t   validSamples_    = 0;
    uint32_t sampleRate_      = kAudioSampleRate;
};

}  // namespace cw
