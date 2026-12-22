#include "psram_audio_ring.h"
#include <stdlib.h>
#include <string.h>

#if !defined(NATIVE_TEST) && defined(BOARD_HAS_PSRAM)
  #include <esp_heap_caps.h>
#endif

namespace cw {

PsramAudioRingBuffer::PsramAudioRingBuffer(size_t capacityBytes, uint32_t sampleRate)
    : capacitySamples_(capacityBytes / sizeof(int16_t)), sampleRate_(sampleRate) {}

PsramAudioRingBuffer::~PsramAudioRingBuffer() {
    if (buf_) {
        free(buf_);
        buf_ = nullptr;
    }
}

bool PsramAudioRingBuffer::begin() {
    if (buf_ != nullptr) return true;
    if (capacitySamples_ == 0) return false;

    size_t bytes = capacitySamples_ * sizeof(int16_t);
#if !defined(NATIVE_TEST) && defined(BOARD_HAS_PSRAM)
    buf_ = static_cast<int16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
    buf_ = static_cast<int16_t*>(malloc(bytes));
#endif
    writePos_     = 0;
    validSamples_ = 0;
    return (buf_ != nullptr);
}

void PsramAudioRingBuffer::clear() {
    writePos_     = 0;
    validSamples_ = 0;
}

void PsramAudioRingBuffer::pushSamples(const int16_t* samples, size_t count) {
    if (!buf_ || !samples || count == 0) return;

    // If incoming chunk is larger than capacity, keep only the tail
    if (count >= capacitySamples_) {
        samples += (count - capacitySamples_);
        count = capacitySamples_;
    }

    size_t firstPart = capacitySamples_ - writePos_;
    if (firstPart > count) firstPart = count;
    memcpy(buf_ + writePos_, samples, firstPart * sizeof(int16_t));

    size_t rem = count - firstPart;
    if (rem > 0) {
        memcpy(buf_, samples + firstPart, rem * sizeof(int16_t));
    }

    writePos_ = (writePos_ + count) % capacitySamples_;
    validSamples_ += count;
    if (validSamples_ > capacitySamples_) {
        validSamples_ = capacitySamples_;
    }
}

uint32_t PsramAudioRingBuffer::bufferedSeconds() const {
    if (sampleRate_ == 0) return 0;
    return static_cast<uint32_t>(validSamples_ / sampleRate_);
}

uint32_t PsramAudioRingBuffer::maxSeconds() const {
    if (sampleRate_ == 0) return 0;
    return static_cast<uint32_t>(capacitySamples_ / sampleRate_);
}

size_t PsramAudioRingBuffer::exportPcm(uint32_t lookbackSec, PcmChunkCallback cb, void* userCtx) {
    if (!buf_ || !cb || validSamples_ == 0) return 0;

    size_t samplesToExport = validSamples_;
    if (lookbackSec > 0) {
        size_t req = static_cast<size_t>(lookbackSec) * sampleRate_;
        if (req < samplesToExport) {
            samplesToExport = req;
        }
    }

    // Compute chronological start index (oldest sample to export)
    size_t startPos = (writePos_ + capacitySamples_ - samplesToExport) % capacitySamples_;
    size_t totalBytes = 0;

    size_t firstSamples = capacitySamples_ - startPos;
    if (firstSamples > samplesToExport) firstSamples = samplesToExport;

    constexpr size_t kChunkSamples = 1024;  // 2 KB chunks
    auto streamSpan = [&](size_t offset, size_t count) -> bool {
        size_t sent = 0;
        while (sent < count) {
            size_t n = count - sent;
            if (n > kChunkSamples) n = kChunkSamples;
            size_t bytes = n * sizeof(int16_t);
            if (!cb(reinterpret_cast<const uint8_t*>(buf_ + offset + sent), bytes, userCtx)) {
                return false;
            }
            sent += n;
            totalBytes += bytes;
        }
        return true;
    };

    if (!streamSpan(startPos, firstSamples)) {
        return totalBytes;
    }

    size_t remSamples = samplesToExport - firstSamples;
    if (remSamples > 0) {
        streamSpan(0, remSamples);
    }

    return totalBytes;
}

}  // namespace cw
