#if !defined(NATIVE_TEST)

#include "sd_audio_ring.h"
#include <stdio.h>
#include <string.h>

namespace cw {

SdAudioRingBuffer::SdAudioRingBuffer(uint32_t sampleRate)
    : sampleRate_(sampleRate),
      segmentMaxBytes_(sampleRate * sizeof(int16_t) * kSegmentSec) {}

SdAudioRingBuffer::~SdAudioRingBuffer() {
    if (curFile_) {
        flushStageToSd();
        curFile_.close();
    }
}

void SdAudioRingBuffer::segmentPath(size_t segIdx, char* out, size_t outSize) {
    snprintf(out, outSize, "%s/seg_%02u.raw", kPathRingDir, static_cast<unsigned>(segIdx));
}

bool SdAudioRingBuffer::begin() {
    if (!SD.exists(kPathRingDir)) {
        if (!SD.mkdir(kPathRingDir)) {
            active_ = false;
            return false;
        }
    }

    memset(segSizes_, 0, sizeof(segSizes_));
    curSegIdx_          = 0;
    curSegBytes_        = 0;
    stageCount_         = 0;
    wrapped_            = false;
    totalBytesBuffered_ = 0;

    active_ = openSegment(0);
    return active_;
}

void SdAudioRingBuffer::clear() {
    if (!active_) return;
    if (curFile_) {
        curFile_.close();
    }
    memset(segSizes_, 0, sizeof(segSizes_));
    curSegIdx_          = 0;
    curSegBytes_        = 0;
    stageCount_         = 0;
    wrapped_            = false;
    totalBytesBuffered_ = 0;
    active_ = openSegment(0);
}

bool SdAudioRingBuffer::openSegment(size_t segIdx) {
    if (curFile_) {
        curFile_.close();
    }

    char path[48];
    segmentPath(segIdx, path, sizeof(path));
    if (SD.exists(path)) {
        SD.remove(path);
    }

    curFile_ = SD.open(path, FILE_WRITE);
    if (!curFile_) {
        return false;
    }

    // Subtract overwritten segment's bytes from running total
    if (totalBytesBuffered_ >= segSizes_[segIdx]) {
        totalBytesBuffered_ -= segSizes_[segIdx];
    } else {
        totalBytesBuffered_ = 0;
    }
    segSizes_[segIdx] = 0;
    curSegIdx_        = segIdx;
    curSegBytes_      = 0;
    return true;
}

void SdAudioRingBuffer::flushStageToSd() {
    if (!active_ || stageCount_ == 0 || !curFile_) return;

    size_t bytes = stageCount_ * sizeof(int16_t);
    size_t written = curFile_.write(reinterpret_cast<const uint8_t*>(stageBuf_), bytes);
    curFile_.flush();

    curSegBytes_          += written;
    segSizes_[curSegIdx_]  = curSegBytes_;
    totalBytesBuffered_   += written;
    stageCount_            = 0;

    if (curSegBytes_ >= segmentMaxBytes_) {
        size_t nextSeg = (curSegIdx_ + 1) % kNumSegments;
        if (nextSeg == 0) {
            wrapped_ = true;
        }
        active_ = openSegment(nextSeg);
    }
}

void SdAudioRingBuffer::pushSamples(const int16_t* samples, size_t count) {
    if (!active_ || !samples || count == 0) return;

    size_t offset = 0;
    while (offset < count) {
        size_t space = kStageSamples - stageCount_;
        size_t take  = count - offset;
        if (take > space) take = space;

        memcpy(stageBuf_ + stageCount_, samples + offset, take * sizeof(int16_t));
        stageCount_ += take;
        offset      += take;

        if (stageCount_ >= kStageSamples) {
            flushStageToSd();
        }
    }
}

uint32_t SdAudioRingBuffer::bufferedSeconds() const {
    uint32_t bytesPerSec = sampleRate_ * sizeof(int16_t);
    if (bytesPerSec == 0) return 0;
    uint32_t total = totalBytesBuffered_ + static_cast<uint32_t>(stageCount_ * sizeof(int16_t));
    return total / bytesPerSec;
}

uint32_t SdAudioRingBuffer::maxSeconds() const {
    return static_cast<uint32_t>(kNumSegments * kSegmentSec);
}

size_t SdAudioRingBuffer::exportPcm(uint32_t lookbackSec, PcmChunkCallback cb, void* userCtx) {
    if (!active_ || !cb) return 0;

    // Flush any staged SRAM samples to current segment first
    flushStageToSd();
    if (curFile_) {
        curFile_.close();
    }

    // Build chronological list of populated segments (oldest -> newest)
    size_t order[kNumSegments];
    size_t orderCount = 0;
    if (wrapped_) {
        for (size_t i = 1; i <= kNumSegments; ++i) {
            size_t idx = (curSegIdx_ + i) % kNumSegments;
            if (segSizes_[idx] > 0) order[orderCount++] = idx;
        }
    } else {
        for (size_t i = 0; i <= curSegIdx_; ++i) {
            if (segSizes_[i] > 0) order[orderCount++] = i;
        }
    }

    // Calculate total available bytes and optional lookback skip
    size_t availBytes = 0;
    for (size_t i = 0; i < orderCount; ++i) {
        availBytes += segSizes_[order[i]];
    }

    size_t skipBytes = 0;
    if (lookbackSec > 0) {
        size_t reqBytes = static_cast<size_t>(lookbackSec) * sampleRate_ * sizeof(int16_t);
        if (availBytes > reqBytes) {
            skipBytes = availBytes - reqBytes;
            skipBytes &= ~static_cast<size_t>(1);  // Keep 16-bit sample alignment
        }
    }

    uint8_t ioBuf[2048];
    size_t exportedBytes = 0;

    for (size_t i = 0; i < orderCount; ++i) {
        size_t segIdx = order[i];
        size_t segLen = segSizes_[segIdx];
        if (skipBytes >= segLen) {
            skipBytes -= segLen;
            continue;
        }

        char path[48];
        segmentPath(segIdx, path, sizeof(path));
        File rf = SD.open(path, FILE_READ);
        if (!rf) continue;

        if (skipBytes > 0) {
            rf.seek(skipBytes);
            skipBytes = 0;
        }

        while (rf.available()) {
            size_t n = rf.read(ioBuf, sizeof(ioBuf));
            if (n == 0) break;
            if (!cb(ioBuf, n, userCtx)) {
                rf.close();
                // Reopen current segment for append before returning
                segmentPath(curSegIdx_, path, sizeof(path));
                curFile_ = SD.open(path, FILE_APPEND);
                return exportedBytes;
            }
            exportedBytes += n;
        }
        rf.close();
    }

    // Reopen current segment for continued recording
    char curPath[48];
    segmentPath(curSegIdx_, curPath, sizeof(curPath));
    curFile_ = SD.open(curPath, FILE_APPEND);
    return exportedBytes;
}

}  // namespace cw

#endif  // !NATIVE_TEST
