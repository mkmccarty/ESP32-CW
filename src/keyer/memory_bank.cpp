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
    setStationCallsign(kStationCallsign);
    loadDefaults();
}

void MemoryBank::loadDefaults() {
    memset(slots_, 0, sizeof(slots_));

    // Bank 0: COMMON (M01..M10, accessible from any bank via [C1]..[C0])
    setSlot(0,  "CQ CQ CQ DE [CALL] [CALL] K");
    setSlot(1,  "UR 599 599 QTH [QTH] BK");
    setSlot(2,  "TU 73 DE [CALL] SK");
    setSlot(3,  "[CALL]");
    setSlot(4,  "AGN? AGN?");
    setSlot(5,  "QTH [QTH] [QTH]");
    setSlot(6,  "VVV TEST DE [CALL]");
    setSlot(7,  "SRI QRM PSE AGN");
    setSlot(8,  "QRT TU ALL 73 DE [CALL] SK");
    setSlot(9,  "[M07] [M01]");

    // Bank 1: POTA (M11..M20)
    setSlot(10, "CQ POTA CQ POTA DE [CALL] [CALL] K");
    setSlot(11, "UR 599 599 QTH [QTH] BK");
    setSlot(12, "TU 73 POTA DE [CALL] EE");
    setSlot(13, "QRT POTA TU ALL DE [CALL] SK");
    setSlot(14, "P2P? P2P?");
    setSlot(15, "[CALL]");
    setSlot(16, "AGN?");
    setSlot(17, "B4 TU");

    // Bank 2: SOTA (M21..M30)
    setSlot(20, "CQ SOTA CQ SOTA DE [CALL] [CALL] K");
    setSlot(21, "UR 599 599 QTH [QTH] BK");
    setSlot(22, "TU 73 SOTA DE [CALL] EE");
    setSlot(23, "S2S? S2S?");
    setSlot(24, "QRT SOTA TU ALL DE [CALL] SK");
    setSlot(25, "[CALL]");

    // Bank 3: FD - ARRL Field Day (M31..M40)
    setSlot(30, "CQ FD CQ FD DE [CALL] [CALL] K");
    setSlot(31, "UR 1B 1B QTH [QTH] BK");
    setSlot(32, "TU DE [CALL] FD");
    setSlot(33, "[CALL]");
    setSlot(34, "CLASS? SEC?");

    // Bank 4: CWT - CWops Mini-Test (M41..M50)
    setSlot(40, "CQ CWT DE [CALL]");
    setSlot(41, "TU [CALL]");
    setSlot(42, "[CALL]");
    setSlot(43, "NR? AGN?");

    // Bank 5: SS - ARRL Sweepstakes (M51..M60)
    setSlot(50, "CQ SS DE [CALL] [CALL] K");
    setSlot(51, "TU DE [CALL] SS");
    setSlot(52, "[CALL]");
    setSlot(53, "CK? SEC?");

    // Bank 6: DX - DX / Cut-Number Contest (M61..M70)
    setSlot(60, "CQ TEST DE [CALL] [CALL]");
    setSlot(61, "5NN TU");
    setSlot(62, "TU DE [CALL]");
    setSlot(63, "[CALL]");
    setSlot(64, "AGN?");

    // Bank 7: RAG - Casual Ragchew / SKCC (M71..M80)
    setSlot(70, "CQ CQ CQ DE [CALL] [CALL] PSE K");
    setSlot(71, "[TOD] UR RST 599 599 QTH [QTH] BK");
    setSlot(72, "FB OM TNX FER QSO 73 DE [CALL] SK");
    setSlot(73, "RIG QRP 5W ANT WIRE");
    setSlot(74, "HW CPY? BK");

    // Banks 8 & 9: USR1 (M81..M90) & USR2 (M91..M100) left empty for user customization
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

void MemoryBank::setStationCallsign(const char* call) {
    if (!call || call[0] == '\0') {
        snprintf(callsign_, sizeof(callsign_), "%s", kStationCallsign);
        return;
    }
    size_t i = 0;
    while (call[i] && i + 1 < sizeof(callsign_)) {
        callsign_[i] = static_cast<char>(toupper(static_cast<unsigned char>(call[i])));
        i++;
    }
    callsign_[i] = '\0';
}

void MemoryBank::setGreeting(const char* greet) {
    if (!greet || greet[0] == '\0') {
        snprintf(greeting_, sizeof(greeting_), "GM");
        return;
    }
    size_t i = 0;
    while (greet[i] && i + 1 < sizeof(greeting_)) {
        greeting_[i] = static_cast<char>(toupper(static_cast<unsigned char>(greet[i])));
        i++;
    }
    greeting_[i] = '\0';
}

const char* MemoryBank::greetingForHour(uint8_t localHour24) {
    uint8_t h = localHour24 % 24;
    if (h >= 4 && h < 12)  return "GM";  // 04:00 - 11:59 Good Morning
    if (h >= 12 && h < 18) return "GA";  // 12:00 - 17:59 Good Afternoon
    return "GE";                         // 18:00 - 03:59 Good Evening
}

void MemoryBank::expandRecursive(uint8_t index, uint8_t depth, char* outBuf, size_t outBufSize, size_t& pos) const {
    if (index >= kTotalMemories || depth > kMaxChainDepth) return;
    const char* src = slots_[index];
    size_t i = 0;
    while (src[i] != '\0') {
        // Check for [TOD], [GREET], or [GM] macro -> automatic GM / GA / GE
        if (src[i] == '[') {
            if (toupper(static_cast<unsigned char>(src[i + 1])) == 'T' &&
                toupper(static_cast<unsigned char>(src[i + 2])) == 'O' &&
                toupper(static_cast<unsigned char>(src[i + 3])) == 'D' &&
                src[i + 4] == ']') {
                appendStrSafe(outBuf, outBufSize, pos, greeting_);
                i += 5;
                continue;
            }
            if (toupper(static_cast<unsigned char>(src[i + 1])) == 'G' &&
                toupper(static_cast<unsigned char>(src[i + 2])) == 'M' &&
                src[i + 3] == ']') {
                appendStrSafe(outBuf, outBufSize, pos, greeting_);
                i += 4;
                continue;
            }
            if (toupper(static_cast<unsigned char>(src[i + 1])) == 'G' &&
                toupper(static_cast<unsigned char>(src[i + 2])) == 'R' &&
                toupper(static_cast<unsigned char>(src[i + 3])) == 'E' &&
                toupper(static_cast<unsigned char>(src[i + 4])) == 'E' &&
                toupper(static_cast<unsigned char>(src[i + 5])) == 'T' &&
                src[i + 6] == ']') {
                appendStrSafe(outBuf, outBufSize, pos, greeting_);
                i += 7;
                continue;
            }
        }
        // Check for [CALL] macro -> station callsign
        if (src[i] == '[' &&
            toupper(static_cast<unsigned char>(src[i + 1])) == 'C' &&
            toupper(static_cast<unsigned char>(src[i + 2])) == 'A' &&
            toupper(static_cast<unsigned char>(src[i + 3])) == 'L' &&
            toupper(static_cast<unsigned char>(src[i + 4])) == 'L' &&
            src[i + 5] == ']') {
            const char* sub = (callsign_[0] != '\0') ? callsign_ : kStationCallsign;
            appendStrSafe(outBuf, outBufSize, pos, sub);
            i += 6;
            continue;
        }
        // Check for [QTH] macro -> live Maidenhead grid square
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
        // Check for COMMON bank shorthand reference: [C1]..[C9] -> M01..M09, [C0] -> M10
        if (src[i] == '[' && (src[i + 1] == 'C' || src[i + 1] == 'c') &&
            isdigit(static_cast<unsigned char>(src[i + 2])) && src[i + 3] == ']') {
            uint8_t cIdx = (src[i + 2] == '0') ? 9 : static_cast<uint8_t>(src[i + 2] - '1');
            expandRecursive(cIdx, depth + 1, outBuf, outBufSize, pos);
            i += 4;
            continue;
        }
        // Check for embedded memory reference: [M1]..[M100] or [M01]..[M100]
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
