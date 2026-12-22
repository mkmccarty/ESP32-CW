#pragma once

#if !defined(NATIVE_TEST)

#include <SD.h>
#include "storage/audio_ring.h"

namespace cw {

// Segmented rolling SD card ring buffer for 0 MB PSRAM boards (Cardputer-ADV).
// Uses an 8 KB SRAM staging buffer flushed into 20 x 30s rotating raw PCM files
// (/cw_ring/seg_00.raw .. seg_19.raw) = 10 minutes of continuous rolling audio.
class SdAudioRingBuffer : public IAudioRingBuffer {
public:
    static constexpr size_t   kSegmentSec      = 30;
    static constexpr size_t   kNumSegments     = 20;  // 20 * 30s = 600s (10 min)
    static constexpr size_t   kStageSamples    = 4096; // 8 KB = 0.5 s at 8 kHz 16-bit

    explicit SdAudioRingBuffer(uint32_t sampleRate = kAudioSampleRate);
    ~SdAudioRingBuffer() override;

    bool begin() override;
    void clear() override;
    void pushSamples(const int16_t* samples, size_t count) override;
    uint32_t bufferedSeconds() const override;
    uint32_t maxSeconds() const override;
    bool isPsramBackend() const override { return false; }
    bool isActive() const override { return active_; }
    size_t exportPcm(uint32_t lookbackSec, PcmChunkCallback cb, void* userCtx) override;

private:
    bool openSegment(size_t segIdx);
    void flushStageToSd();
    static void segmentPath(size_t segIdx, char* out, size_t outSize);

    uint32_t sampleRate_      = kAudioSampleRate;
    size_t   segmentMaxBytes_ = 0;
    bool     active_          = false;

    int16_t  stageBuf_[kStageSamples] = {};
    size_t   stageCount_      = 0;

    File     curFile_;
    size_t   curSegIdx_       = 0;
    size_t   curSegBytes_     = 0;
    size_t   segSizes_[kNumSegments] = {};
    bool     wrapped_         = false;
    uint32_t totalBytesBuffered_ = 0;
};

}  // namespace cw

#endif  // !NATIVE_TEST
