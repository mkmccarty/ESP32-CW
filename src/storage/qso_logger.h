#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "storage/audio_ring.h"
#include "gps/gps_qth.h"

namespace cw {

// Circular RX/TX CW transcript buffer (portable C++, testable on host)
class CwTranscriptBuffer {
public:
    static constexpr size_t kCapacity = 4096;

    void clear();
    void appendRx(char c);
    void appendTx(char c);

    // Copies the buffered transcript chronologically into outBuf (null-terminated)
    size_t copyText(char* outBuf, size_t outBufSize) const;
    size_t length() const { return count_; }

private:
    enum class Dir : uint8_t { None = 0, Rx, Tx };

    void pushRawChar(char c);
    void pushRawStr(const char* s);

    char   buf_[kCapacity] = {};
    size_t writePos_       = 0;
    size_t count_          = 0;
    Dir    lastDir_        = Dir::None;
};

struct QsoLogMetadata {
    uint8_t   keyerWpm     = 20;
    uint8_t   rxWpm        = 0;
    uint16_t  rxPitchHz    = 700;
    uint32_t  lookbackSec  = 0;  // 0 = export entire ring buffer
    char      stationCallsign[16] = {};
    GpsStatus gps;
};

struct QsoSaveResult {
    bool     ok           = false;
    uint32_t qsoNumber    = 0;
    uint32_t audioBytes   = 0;
    uint32_t audioSec     = 0;
};

class QsoLogger {
public:
    bool begin();

    CwTranscriptBuffer& transcript() { return transcript_; }
    const CwTranscriptBuffer& transcript() const { return transcript_; }

    uint32_t savedCount() const { return savedCount_; }

    // Saves /cw_logs/QSO_XXXX.wav + QSO_XXXX.txt + appends /cw_logs/logbook.adi
    QsoSaveResult saveLog(IAudioRingBuffer& ring, const QsoLogMetadata& meta);

private:
    CwTranscriptBuffer transcript_;
    uint32_t           nextQsoNum_ = 1;
    uint32_t           savedCount_ = 0;
};

}  // namespace cw
