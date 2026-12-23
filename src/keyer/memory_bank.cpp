#include "memory_bank.h"
#include "morse_table.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace cw {

namespace {

bool appendCharSafe(char* buf, size_t bufSize, size_t& pos, char c) {
    if (pos + 1 >= bufSize) return false;
    buf[pos++] = c;
    buf[pos] = '\0';
    return true;
}

bool appendStrSafe(char* buf, size_t bufSize, size_t& pos, const char* s) {
    if (!s) return true;
    while (*s) {
        if (!appendCharSafe(buf, bufSize, pos, *s++)) return false;
    }
    return true;
}

}  // namespace

MemoryBank::MemoryBank() {
    loadDefaults();
}

void MemoryBank::loadDefaults() {
    memset(slots_, 0, sizeof(slots_));
    char buf[kMaxSlotLen];
    snprintf(buf, sizeof(buf), "CQ CQ CQ DE %s %s K", kStationCallsign, kStationCallsign);
    setSlot(0, buf);
    setSlot(1, "UR 599 599 QTH [QTH] BK");
    snprintf(buf, sizeof(buf), "TU 73 DE %s SK", kStationCallsign);
    setSlot(2, buf);
    snprintf(buf, sizeof(buf), "VVV TEST DE %s", kStationCallsign);
    setSlot(3, buf);
    snprintf(buf, sizeof(buf), "CQ POTA CQ POTA DE %s K", kStationCallsign);
    setSlot(4, buf);
    setSlot(5, "[M04] [M01]");  // Example chained memory
}

uint8_t MemoryBank::toIndex(uint8_t chapter, uint8_t slotInChapter) {
    if (chapter >= kMemoryChapters) chapter = kMemoryChapters - 1;
    if (slotInChapter >= kMemorySlotsPerChapter) slotInChapter = kMemorySlotsPerChapter - 1;
    return static_cast<uint8_t>(chapter * kMemorySlotsPerChapter + slotInChapter);
}

const char* MemoryBank::getSlot(uint8_t index) const {
    if (index >= kTotalMemories) return "";
    return slots_[index];
}

bool MemoryBank::setSlot(uint8_t index, const char* text) {
    if (index >= kTotalMemories || !text) return false;
    snprintf(slots_[index], kMaxSlotLen, "%s", text);
    return true;
}

void MemoryBank::clearSlot(uint8_t index) {
    if (index >= kTotalMemories) return;
    slots_[index][0] = '\0';
}

void MemoryBank::setQthGrid(const char* grid) {
    if (!grid || grid[0] == '\0' || grid[0] == '-') {
        qthGrid_[0] = '\0';
        return;
    }
    size_t i = 0;
    while (grid[i] && i + 1 < sizeof(qthGrid_)) {
        qthGrid_[i] = static_cast<char>(toupper(static_cast<unsigned char>(grid[i])));
        i++;
    }
    qthGrid_[i] = '\0';
}

void MemoryBank::expandRecursive(uint8_t index, uint8_t depth, char* outBuf, size_t outBufSize, size_t& pos) const {
    if (index >= kTotalMemories || depth > kMaxChainDepth) return;
    const char* src = slots_[index];
    size_t i = 0;
    while (src[i] != '\0') {
        // Check for [QTH] macro -> live 6-char Maidenhead grid square
        if (src[i] == '[' &&
            toupper(static_cast<unsigned char>(src[i + 1])) == 'Q' &&
            toupper(static_cast<unsigned char>(src[i + 2])) == 'T' &&
            toupper(static_cast<unsigned char>(src[i + 3])) == 'H' &&
            src[i + 4] == ']') {
            const char* sub = (qthGrid_[0] != '\0') ? qthGrid_ : "QTH";
            appendStrSafe(outBuf, outBufSize, pos, sub);
            i += 5;
            continue;
        }
        // Check for IK2 embedded memory reference: [M1]..[M56] or [M01]..[M56]
        if (src[i] == '[' && (src[i + 1] == 'M' || src[i + 1] == 'm')) {
            size_t j = i + 2;
            uint32_t num = 0;
            size_t digits = 0;
            while (isdigit(static_cast<unsigned char>(src[j])) && digits < 3) {
                num = num * 10 + static_cast<uint32_t>(src[j] - '0');
                j++;
                digits++;
            }
            if (digits > 0 && src[j] == ']' && num >= 1 && num <= kTotalMemories) {
                expandRecursive(static_cast<uint8_t>(num - 1), depth + 1, outBuf, outBufSize, pos);
                i = j + 1;
                continue;
            }
        }
        if (!appendCharSafe(outBuf, outBufSize, pos, src[i])) {
            return;
        }
        i++;
    }
}

size_t MemoryBank::expandSlot(uint8_t index, char* outBuf, size_t outBufSize) const {
    if (!outBuf || outBufSize == 0) return 0;
    outBuf[0] = '\0';
    size_t pos = 0;
    expandRecursive(index, 0, outBuf, outBufSize, pos);
    return pos;
}

bool MemoryBank::playSlot(uint8_t index, KeyerEngine& keyer) const {
    char expanded[kMaxExpandedLen];
    size_t len = expandSlot(index, expanded, sizeof(expanded));
    if (len == 0) return false;
    return keyer.enqueueText(expanded) > 0;
}

void MemoryBank::startBeacon(uint8_t slotIndex, uint32_t nowMs) {
    if (slotIndex >= kTotalMemories) return;
    beacon_.slotIndex = slotIndex;
    beacon_.enabled   = true;
    // Trigger immediately on next updateBeacon() tick
    uint32_t intervalMs = static_cast<uint32_t>(beacon_.intervalSec) * 1000UL;
    beaconLastDoneMs_   = nowMs - intervalMs;
    beaconWasSending_   = false;
}

void MemoryBank::stopBeacon() {
    beacon_.enabled   = false;
    beaconWasSending_ = false;
}

void MemoryBank::updateBeacon(uint32_t nowMs, uint32_t nowUs, KeyerEngine& keyer) {
    if (!beacon_.enabled) return;

    bool sending = keyer.isSendingAutoText() || keyer.isTransmitting(nowUs);
    if (sending) {
        beaconWasSending_ = true;
        return;
    }

    if (beaconWasSending_) {
        beaconWasSending_ = false;
        beaconLastDoneMs_ = nowMs;
        return;
    }

    uint32_t intervalMs = static_cast<uint32_t>(beacon_.intervalSec) * 1000UL;
    if (intervalMs < 2000UL) intervalMs = 2000UL;

    if (static_cast<uint32_t>(nowMs - beaconLastDoneMs_) >= intervalMs) {
        if (playSlot(beacon_.slotIndex, keyer)) {
            beaconWasSending_ = true;
        } else {
            // Empty slot: stop beacon rather than spinning
            beacon_.enabled = false;
        }
    }
}

// ---------------------------------------------------------------------------
// Paddle / Straight-Key Memory Recorder
// ---------------------------------------------------------------------------
void MemoryBank::startPaddleRecord(uint8_t slotIndex) {
    if (slotIndex >= kTotalMemories) return;
    recActive_        = true;
    recSlot_          = slotIndex;
    recBuf_[0]        = '\0';
    recLen_           = 0;
    recSym_[0]        = '\0';
    recSymLen_        = 0;
    recPrevKeyDown_   = false;
    recEdgeUs_        = 0;
    recHasStarted_    = false;
    recWordSpaceSent_ = false;
}

void MemoryBank::cancelPaddleRecord() {
    recActive_ = false;
}

bool MemoryBank::finishPaddleRecord() {
    if (!recActive_) return false;
    flushRecordedSymbol();
    // Trim trailing spaces
    while (recLen_ > 0 && recBuf_[recLen_ - 1] == ' ') {
        recBuf_[--recLen_] = '\0';
    }
    setSlot(recSlot_, recBuf_);
    recActive_ = false;
    return true;
}

void MemoryBank::flushRecordedSymbol() {
    if (recSymLen_ == 0) return;
    recSym_[recSymLen_] = '\0';
    char decoded = decodeMorseToChar(recSym_);
    if (decoded != 0 && recLen_ + 1 < kMaxSlotLen) {
        recBuf_[recLen_++] = decoded;
        recBuf_[recLen_]   = '\0';
    }
    recSymLen_ = 0;
    recSym_[0] = '\0';
}

void MemoryBank::updatePaddleRecord(uint32_t nowUs, bool keyDown, uint32_t ditDurationUs) {
    if (!recActive_) return;
    if (ditDurationUs < 5000) ditDurationUs = 5000;

    if (keyDown && !recPrevKeyDown_) {
        // Rising edge (key down)
        recPrevKeyDown_   = true;
        recEdgeUs_        = nowUs;
        recHasStarted_    = true;
        recWordSpaceSent_ = false;
    } else if (!keyDown && recPrevKeyDown_) {
        // Falling edge (key up) -> classify dit vs dah (threshold = 2.0 * dit)
        uint32_t markUs = nowUs - recEdgeUs_;
        recPrevKeyDown_ = false;
        recEdgeUs_      = nowUs;
        if (recSymLen_ + 1 < sizeof(recSym_)) {
            recSym_[recSymLen_++] = (markUs >= ditDurationUs * 2UL) ? '-' : '.';
            recSym_[recSymLen_]   = '\0';
        }
    } else if (!keyDown && recHasStarted_) {
        // Measure silence gap for char space (~2.5 dits) and word space (~6 dits)
        uint32_t gapUs = nowUs - recEdgeUs_;
        if (recSymLen_ > 0 && gapUs >= (ditDurationUs * 5UL) / 2UL) {
            flushRecordedSymbol();
        }
        if (recSymLen_ == 0 && !recWordSpaceSent_ && recLen_ > 0 && gapUs >= ditDurationUs * 6UL) {
            if (recLen_ + 1 < kMaxSlotLen && recBuf_[recLen_ - 1] != ' ') {
                recBuf_[recLen_++] = ' ';
                recBuf_[recLen_]   = '\0';
            }
            recWordSpaceSent_ = true;
        }
    }
}

// ---------------------------------------------------------------------------
// Compact, Zero-Dependency JSON Serialization for /cw_config/memories.json
// ---------------------------------------------------------------------------
size_t MemoryBank::serializeJson(char* outBuf, size_t outBufSize) const {
    if (!outBuf || outBufSize == 0) return 0;
    size_t pos = 0;
    outBuf[0] = '\0';

    char hdr[128];
    snprintf(hdr, sizeof(hdr),
             "{\n  \"beacon\":{\"slot\":%u,\"interval\":%u,\"auto\":%s},\n  \"slots\":{\n",
             static_cast<unsigned>(beacon_.slotIndex),
             static_cast<unsigned>(beacon_.intervalSec),
             beacon_.autoStart ? "true" : "false");
    if (!appendStrSafe(outBuf, outBufSize, pos, hdr)) return pos;

    bool first = true;
    for (uint8_t i = 0; i < kTotalMemories; ++i) {
        if (slots_[i][0] == '\0') continue;
        if (!first) {
            if (!appendStrSafe(outBuf, outBufSize, pos, ",\n")) return pos;
        }
        first = false;

        char keyBuf[16];
        snprintf(keyBuf, sizeof(keyBuf), "    \"%u\":\"", static_cast<unsigned>(i));
        if (!appendStrSafe(outBuf, outBufSize, pos, keyBuf)) return pos;

        for (const char* p = slots_[i]; *p; ++p) {
            if (*p == '"' || *p == '\\') {
                if (!appendCharSafe(outBuf, outBufSize, pos, '\\')) return pos;
            }
            if (*p >= 32 && *p <= 126) {
                if (!appendCharSafe(outBuf, outBufSize, pos, *p)) return pos;
            }
        }
        if (!appendCharSafe(outBuf, outBufSize, pos, '"')) return pos;
    }

    appendStrSafe(outBuf, outBufSize, pos, "\n  }\n}\n");
    return pos;
}

bool MemoryBank::deserializeJson(const char* json, size_t len) {
    if (!json || len == 0) return false;

    // Reset slots before parsing
    memset(slots_, 0, sizeof(slots_));

    // Parse beacon metadata if present
    const char* bcn = strstr(json, "\"beacon\"");
    if (bcn) {
        const char* pSlot = strstr(bcn, "\"slot\"");
        if (pSlot) {
            const char* col = strchr(pSlot, ':');
            if (col) {
                unsigned v = 0;
                if (sscanf(col + 1, "%u", &v) == 1 && v < kTotalMemories) {
                    beacon_.slotIndex = static_cast<uint8_t>(v);
                }
            }
        }
        const char* pInt = strstr(bcn, "\"interval\"");
        if (pInt) {
            const char* col = strchr(pInt, ':');
            if (col) {
                unsigned v = 10;
                if (sscanf(col + 1, "%u", &v) == 1 && v >= 2 && v <= 3600) {
                    beacon_.intervalSec = static_cast<uint16_t>(v);
                }
            }
        }
        const char* pAuto = strstr(bcn, "\"auto\"");
        if (pAuto) {
            const char* col = strchr(pAuto, ':');
            if (col) {
                while (*col == ':' || *col == ' ') col++;
                beacon_.autoStart = (strncmp(col, "true", 4) == 0);
            }
        }
    }

    // Parse "slots":{ "0":"...", ... }
    const char* slotsPos = strstr(json, "\"slots\"");
    if (!slotsPos) return false;
    const char* p = strchr(slotsPos, '{');
    if (!p) return false;
    p++;

    const char* end = json + len;
    while (p < end && *p && *p != '}') {
        // Find opening quote of key
        while (p < end && *p && *p != '"' && *p != '}') p++;
        if (p >= end || *p != '"') break;
        p++;

        unsigned idx = 0;
        bool hasDigits = false;
        while (p < end && isdigit(static_cast<unsigned char>(*p))) {
            idx = idx * 10 + static_cast<unsigned>(*p - '0');
            hasDigits = true;
            p++;
        }
        // Skip to ':' then opening '"' of value
        while (p < end && *p && *p != ':') p++;
        if (p >= end || *p != ':') break;
        p++;
        while (p < end && *p && *p != '"') p++;
        if (p >= end || *p != '"') break;
        p++;

        char val[kMaxSlotLen];
        size_t vlen = 0;
        while (p < end && *p && *p != '"') {
            if (*p == '\\' && (p + 1) < end) {
                p++;
            }
            if (vlen + 1 < kMaxSlotLen) {
                val[vlen++] = *p;
            }
            p++;
        }
        val[vlen] = '\0';
        if (p < end && *p == '"') p++;

        if (hasDigits && idx < kTotalMemories) {
            setSlot(static_cast<uint8_t>(idx), val);
        }
    }
    return true;
}

}  // namespace cw
