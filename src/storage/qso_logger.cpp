#include "qso_logger.h"
#include <stdio.h>
#include <string.h>

#if !defined(NATIVE_TEST)
  #include <SD.h>
#endif

namespace cw {

// ---------------------------------------------------------------------------
// CwTranscriptBuffer (Circular RX/TX CW Text History)
// ---------------------------------------------------------------------------
void CwTranscriptBuffer::clear() {
    writePos_ = 0;
    count_    = 0;
    lastDir_  = Dir::None;
}

void CwTranscriptBuffer::pushRawChar(char c) {
    buf_[writePos_] = c;
    writePos_ = (writePos_ + 1) % kCapacity;
    if (count_ < kCapacity) {
        count_++;
    }
}

void CwTranscriptBuffer::pushRawStr(const char* s) {
    if (!s) return;
    while (*s) {
        pushRawChar(*s++);
    }
}

void CwTranscriptBuffer::appendRx(char c) {
    if (c == '\r') return;
    if (lastDir_ != Dir::Rx) {
        if (count_ > 0) pushRawChar('\n');
        pushRawStr("[RX] ");
        lastDir_ = Dir::Rx;
    }
    pushRawChar(c);
}

void CwTranscriptBuffer::appendTx(char c) {
    if (c == '\r') return;
    if (lastDir_ != Dir::Tx) {
        if (count_ > 0) pushRawChar('\n');
        pushRawStr("[TX] ");
        lastDir_ = Dir::Tx;
    }
    pushRawChar(c);
}

size_t CwTranscriptBuffer::copyText(char* outBuf, size_t outBufSize) const {
    if (!outBuf || outBufSize == 0) return 0;
    if (count_ == 0) {
        outBuf[0] = '\0';
        return 0;
    }

    size_t toCopy = count_;
    if (toCopy >= outBufSize) {
        toCopy = outBufSize - 1;
    }

    size_t startPos = (writePos_ + kCapacity - toCopy) % kCapacity;
    size_t first = kCapacity - startPos;
    if (first > toCopy) first = toCopy;

    memcpy(outBuf, buf_ + startPos, first);
    size_t rem = toCopy - first;
    if (rem > 0) {
        memcpy(outBuf + first, buf_, rem);
    }
    outBuf[toCopy] = '\0';
    return toCopy;
}

// ---------------------------------------------------------------------------
// QsoLogger (SD Card WAV + TXT + ADIF Export)
// ---------------------------------------------------------------------------
#if !defined(NATIVE_TEST)

namespace {

bool wavChunkWriter(const uint8_t* data, size_t len, void* ctx) {
    File* f = static_cast<File*>(ctx);
    if (!f || !(*f)) return false;
    return f->write(data, len) == len;
}

}  // namespace

bool QsoLogger::begin() {
    if (!SD.exists(kPathLogsDir)) {
        if (!SD.mkdir(kPathLogsDir)) {
            return false;
        }
    }

    // Scan /cw_logs for highest QSO_XXXX.wav number
    uint32_t maxNum = 0;
    uint32_t count  = 0;
    File dir = SD.open(kPathLogsDir);
    if (dir && dir.isDirectory()) {
        File entry = dir.openNextFile();
        while (entry) {
            const char* name = entry.name();
            const char* base = strrchr(name, '/');
            base = base ? (base + 1) : name;
            unsigned num = 0;
            if (sscanf(base, "QSO_%u.wav", &num) == 1 || sscanf(base, "QSO_%u.WAV", &num) == 1) {
                count++;
                if (num > maxNum) maxNum = num;
            }
            entry.close();
            entry = dir.openNextFile();
        }
        dir.close();
    }

    savedCount_ = count;
    nextQsoNum_ = maxNum + 1;
    return true;
}

QsoSaveResult QsoLogger::saveLog(IAudioRingBuffer& ring, const QsoLogMetadata& meta) {
    QsoSaveResult res;
    if (!SD.exists(kPathLogsDir)) {
        if (!SD.mkdir(kPathLogsDir)) return res;
    }

    uint32_t num = nextQsoNum_;
    char wavPath[48];
    char txtPath[48];
    snprintf(wavPath, sizeof(wavPath), "%s/QSO_%04lu.wav", kPathLogsDir, static_cast<unsigned long>(num));
    snprintf(txtPath, sizeof(txtPath), "%s/QSO_%04lu.txt", kPathLogsDir, static_cast<unsigned long>(num));

    // 1. Export chronological PCM audio with 44-byte RIFF/WAV header
    File wf = SD.open(wavPath, FILE_WRITE);
    if (!wf) return res;

    uint8_t wavHdr[44];
    buildWavHeader(wavHdr, kAudioSampleRate, 1, 16, 0);
    wf.write(wavHdr, sizeof(wavHdr));

    size_t pcmBytes = ring.exportPcm(meta.lookbackSec, wavChunkWriter, &wf);

    // Patch final data size into WAV header
    buildWavHeader(wavHdr, kAudioSampleRate, 1, 16, static_cast<uint32_t>(pcmBytes));
    wf.seek(0);
    wf.write(wavHdr, sizeof(wavHdr));
    wf.close();

    uint32_t audioSec = static_cast<uint32_t>(pcmBytes / (kAudioSampleRate * sizeof(int16_t)));

    // 2. Write paired CW transcript & station metadata (.txt)
    char fmtGrid[7] = {};
    meta.gps.formatGrid(fmtGrid);

    const char* stCall = (meta.stationCallsign[0] != '\0') ? meta.stationCallsign : kStationCallsign;
    File tf = SD.open(txtPath, FILE_WRITE);
    if (tf) {
        char hdr[384];
        snprintf(hdr, sizeof(hdr),
                 "=== ESP32-CW QSO #%04lu (%s) ===\n"
                 "UTC        : %s %sZ\n"
                 "QTH Grid   : %s (%.5f, %.5f, %u sats)\n"
                 "Audio File : QSO_%04lu.wav (%lu sec, %lu Hz 16-bit mono)\n"
                 "Backend    : %s\n"
                 "Keyer WPM  : %u | RX WPM: %u | RX Pitch: %u Hz\n"
                 "--- CW TRANSCRIPT ---\n",
                 static_cast<unsigned long>(num),
                 stCall,
                 meta.gps.utcDate[0] ? meta.gps.utcDate : "--------",
                 meta.gps.utcTime[0] ? meta.gps.utcTime : "------",
                 fmtGrid[0] ? fmtGrid : "NO FIX",
                 meta.gps.latitude,
                 meta.gps.longitude,
                 meta.gps.satellites,
                 static_cast<unsigned long>(num),
                 static_cast<unsigned long>(audioSec),
                 static_cast<unsigned long>(kAudioSampleRate),
                 ring.isPsramBackend() ? "PSRAM" : "SD Ring",
                 meta.keyerWpm,
                 meta.rxWpm,
                 meta.rxPitchHz);
        tf.print(hdr);

        char* textBuf = new (std::nothrow) char[CwTranscriptBuffer::kCapacity + 1];
        if (textBuf) {
            size_t len = transcript_.copyText(textBuf, CwTranscriptBuffer::kCapacity + 1);
            if (len > 0) {
                tf.write(reinterpret_cast<const uint8_t*>(textBuf), len);
            } else {
                tf.print("(no CW text decoded yet)");
            }
            delete[] textBuf;
        }
        tf.print("\n");
        tf.close();
    }

    // 3. Append entry to ADIF logbook (/cw_logs/logbook.adi)
    bool newAdif = !SD.exists(kPathAdifLog);
    File af = SD.open(kPathAdifLog, FILE_APPEND);
    if (af) {
        if (newAdif) {
            af.print("ESP32-CW ADIF Log\n<ADIF_VER:5>3.1.4\n<PROGRAMID:8>ESP32-CW\n<EOH>\n");
        }
        char comment[64];
        snprintf(comment, sizeof(comment), "Audio QSO_%04lu.wav (%lus) RX %uHz",
                 static_cast<unsigned long>(num),
                 static_cast<unsigned long>(audioSec),
                 meta.rxPitchHz);
        char rec[280];
        size_t pos = 0;
        pos += snprintf(rec + pos, sizeof(rec) - pos,
                        "<STATION_CALLSIGN:%u>%s <MODE:2>CW ",
                        static_cast<unsigned>(strlen(stCall)),
                        stCall);
        if (meta.gps.utcDate[0] != '\0') {
            pos += snprintf(rec + pos, sizeof(rec) - pos,
                            "<QSO_DATE:8>%s ", meta.gps.utcDate);
        }
        if (meta.gps.utcTime[0] != '\0') {
            pos += snprintf(rec + pos, sizeof(rec) - pos,
                            "<TIME_ON:6>%s ", meta.gps.utcTime);
        }
        if (fmtGrid[0] != '\0') {
            pos += snprintf(rec + pos, sizeof(rec) - pos,
                            "<MY_GRIDSQUARE:%u>%s ",
                            static_cast<unsigned>(strlen(fmtGrid)),
                            fmtGrid);
        }
        snprintf(rec + pos, sizeof(rec) - pos,
                 "<COMMENT:%u>%s <EOR>\n",
                 static_cast<unsigned>(strlen(comment)),
                 comment);
        af.print(rec);
        af.close();
    }

    nextQsoNum_++;
    savedCount_++;

    res.ok         = true;
    res.qsoNumber  = num;
    res.audioBytes = static_cast<uint32_t>(pcmBytes);
    res.audioSec   = audioSec;
    return res;
}

#endif  // !NATIVE_TEST

}  // namespace cw
