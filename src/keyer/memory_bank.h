#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "keyer/keyer_engine.h"

namespace cw {

struct BeaconConfig {
    bool     enabled     = false;
    uint8_t  slotIndex   = 0;      // 0..55
    uint16_t intervalSec = 10;     // 2..3600 seconds between transmissions
    bool     autoStart   = false;  // IK2 power-up auto-beacon
};

class MemoryBank {
public:
    static constexpr size_t   kMaxSlotLen     = 128;
    static constexpr uint8_t  kMaxChainDepth  = 4;
    static constexpr size_t   kMaxExpandedLen = 512;

    MemoryBank();

    void loadDefaults();

    // Slot access (index 0..99, or bank 0..9, slotInBank 0..9)
    static uint8_t toIndex(uint8_t chapter, uint8_t slotInChapter);
    const char* getSlot(uint8_t index) const;
    bool setSlot(uint8_t index, const char* text);
    void clearSlot(uint8_t index);

    // Expands a slot with recursive chaining ([M01]..[M100], [C1]..[C0]), [CALL], [QTH], and [TOD]/[GREET]/[GM]
    void setQthGrid(const char* grid);
    void setStationCallsign(const char* call);
    const char* stationCallsign() const { return callsign_; }
    void setGreeting(const char* greet);
    const char* greeting() const { return greeting_; }
    static const char* greetingForHour(uint8_t localHour24);
    size_t expandSlot(uint8_t index, char* outBuf, size_t outBufSize) const;

    // Convenience: expand and enqueue directly into KeyerEngine
    bool playSlot(uint8_t index, KeyerEngine& keyer) const;

    // Beacon control & tick
    BeaconConfig& beacon() { return beacon_; }
    const BeaconConfig& beacon() const { return beacon_; }
    void startBeacon(uint8_t slotIndex, uint32_t nowMs);
    void stopBeacon();
    void updateBeacon(uint32_t nowMs, uint32_t nowUs, KeyerEngine& keyer);

    // Paddle / Straight-Key recording into a target slot
    void startPaddleRecord(uint8_t slotIndex);
    void cancelPaddleRecord();
    bool finishPaddleRecord();  // Commits recorded buffer to slotIndex
    bool isRecordingPaddle() const { return recActive_; }
    uint8_t recordingSlot() const { return recSlot_; }
    const char* recordedPreview() const { return recBuf_; }
    void updatePaddleRecord(uint32_t nowUs, bool keyDown, uint32_t ditDurationUs);

    // Human-readable JSON serialization (zero external dependencies)
    size_t serializeJson(char* outBuf, size_t outBufSize) const;
    bool deserializeJson(const char* json, size_t len);

private:
    void expandRecursive(uint8_t index, uint8_t depth, char* outBuf, size_t outBufSize, size_t& pos) const;
    void flushRecordedSymbol();

    char slots_[kTotalMemories][kMaxSlotLen] = {};
    char qthGrid_[8]   = {};
    char callsign_[16] = {};
    char greeting_[4]  = "GM";
    BeaconConfig beacon_;
    uint32_t     beaconLastDoneMs_ = 0;
    bool         beaconWasSending_ = false;

    // Paddle recorder state
    bool     recActive_        = false;
    uint8_t  recSlot_          = 0;
    char     recBuf_[kMaxSlotLen] = {};
    size_t   recLen_           = 0;
    char     recSym_[12]       = {};
    size_t   recSymLen_        = 0;
    bool     recPrevKeyDown_   = false;
    uint32_t recEdgeUs_        = 0;
    bool     recHasStarted_    = false;
    bool     recWordSpaceSent_ = false;
};

}  // namespace cw
