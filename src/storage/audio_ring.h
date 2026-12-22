#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"

namespace cw {

// Callback receiving chronological raw PCM bytes during WAV export
using PcmChunkCallback = bool (*)(const uint8_t* data, size_t len, void* userCtx);

// Board-agnostic rolling audio buffer interface.
// Implemented by SdAudioRingBuffer (Cardputer-ADV, 0MB PSRAM)
// and PsramAudioRingBuffer (future ESP32-S3-N16R8, 8MB PSRAM).
class IAudioRingBuffer {
public:
    virtual ~IAudioRingBuffer() = default;

    virtual bool begin() = 0;
    virtual void clear() = 0;
    virtual void pushSamples(const int16_t* samples, size_t count) = 0;
    virtual uint32_t bufferedSeconds() const = 0;
    virtual uint32_t maxSeconds() const = 0;
    virtual bool isPsramBackend() const = 0;
    virtual bool isActive() const = 0;

    // Streams up to `lookbackSec` of chronological 16-bit mono PCM bytes (0 = all buffered).
    // Returns total PCM bytes streamed.
    virtual size_t exportPcm(uint32_t lookbackSec, PcmChunkCallback cb, void* userCtx) = 0;
};

// Writes a standard 44-byte RIFF/WAVE PCM header (little-endian)
inline void buildWavHeader(uint8_t hdr[44], uint32_t sampleRate, uint16_t channels,
                           uint16_t bitsPerSample, uint32_t dataBytes) {
    auto putU16 = [](uint8_t* p, uint16_t v) {
        p[0] = static_cast<uint8_t>(v & 0xFF);
        p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    };
    auto putU32 = [](uint8_t* p, uint32_t v) {
        p[0] = static_cast<uint8_t>(v & 0xFF);
        p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    };

    uint32_t byteRate   = sampleRate * channels * (bitsPerSample / 8);
    uint16_t blockAlign = channels * (bitsPerSample / 8);
    uint32_t riffSize   = 36 + dataBytes;

    // "RIFF"
    hdr[0] = 'R'; hdr[1] = 'I'; hdr[2] = 'F'; hdr[3] = 'F';
    putU32(hdr + 4, riffSize);
    // "WAVE"
    hdr[8] = 'W'; hdr[9] = 'A'; hdr[10] = 'V'; hdr[11] = 'E';
    // "fmt "
    hdr[12] = 'f'; hdr[13] = 'm'; hdr[14] = 't'; hdr[15] = ' ';
    putU32(hdr + 16, 16);             // PCM fmt chunk size
    putU16(hdr + 20, 1);              // AudioFormat = 1 (PCM)
    putU16(hdr + 22, channels);
    putU32(hdr + 24, sampleRate);
    putU32(hdr + 28, byteRate);
    putU16(hdr + 32, blockAlign);
    putU16(hdr + 34, bitsPerSample);
    // "data"
    hdr[36] = 'd'; hdr[37] = 'a'; hdr[38] = 't'; hdr[39] = 'a';
    putU32(hdr + 40, dataBytes);
}

}  // namespace cw
