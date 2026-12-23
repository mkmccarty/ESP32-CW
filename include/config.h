#pragma once

#include <stdint.h>
#include <stddef.h>

namespace cw {

// Island Keyer II compatible keying modes
enum class KeyerMode : uint8_t {
    IambicB = 0,
    IambicA = 1,
    Ultimatic = 2,
    Straight = 3,
    Tune = 4
};

inline const char* keyerModeShortName(KeyerMode mode) {
    switch (mode) {
        case KeyerMode::IambicB:   return "IAM-B";
        case KeyerMode::IambicA:   return "IAM-A";
        case KeyerMode::Ultimatic: return "ULTIM";
        case KeyerMode::Straight:  return "STRGT";
        case KeyerMode::Tune:      return "TUNE ";
        default:                   return "UNK  ";
    }
}

inline const char* keyerModeFullName(KeyerMode mode) {
    switch (mode) {
        case KeyerMode::IambicB:   return "Iambic B";
        case KeyerMode::IambicA:   return "Iambic A";
        case KeyerMode::Ultimatic: return "Ultimatic";
        case KeyerMode::Straight:  return "Straight Key";
        case KeyerMode::Tune:      return "Tune (Key Down)";
        default:                   return "Unknown";
    }
}

struct KeyerSettings {
    KeyerMode mode        = KeyerMode::IambicB;
    uint8_t   wpm         = 20;      // IK2 range: 5..70 WPM
    uint8_t   farnsworthWpm = 0;     // 0 = Off; if >0 & <wpm, stretches char/word gaps to effective WPM
    uint8_t   weightPct   = 50;      // 30..70% (50 = standard 1:3 dit:dah)
    bool      paddleSwap  = false;   // Swap DIT/DAH paddles
    bool      paddlesEnabled = true; // Enable/disable external paddle input
    uint16_t  sidetoneHz  = 700;     // IK2 range: 250..990 Hz
    uint8_t   sidetoneVol = 128;     // 0..255
    bool      sidetoneMute = false;
    uint16_t  hangTimeMs  = 350;     // Semi-break-in hang before RX resumes
    bool      keyRigEnabled = true;  // Enable/disable GPIO rig keying output
};

struct DecoderSettings {
    uint16_t targetPitchHz = 700;    // 300..1200 Hz
    bool     autoPitch     = true;   // Auto-track strongest CW tone
    bool     enabled       = true;   // Mic listening active
    uint8_t  squelch       = 3;      // 1 (most sensitive) .. 9 (strictest)
};

struct RingBufferStatus {
    bool        active        = false;
    bool        isPsram       = false;
    uint32_t    bufferedSec   = 0;
    uint32_t    maxSec        = 600;
    uint32_t    savedLogCount = 0;
    uint32_t    sdFreeMB      = 0;
};

struct DecoderStatus {
    bool     micRunning    = false;  // True when ES8311 mic capture is active
    bool     toneDetected  = false;
    uint8_t  micLevel      = 0;      // 0..100 raw audio VU level
    uint8_t  signalLevel   = 0;      // 0..100 normalized Goertzel tone level
    uint16_t detectedHz    = 700;
    uint8_t  estimatedWpm  = 0;
};

// Keyer limits matching Island Keyer II
static constexpr uint8_t  kMinWpm          = 5;
static constexpr uint8_t  kMaxWpm          = 70;
static constexpr uint16_t kMinSidetoneHz   = 250;
static constexpr uint16_t kMaxSidetoneHz   = 990;
static constexpr uint8_t  kMinWeightPct    = 30;
static constexpr uint8_t  kMaxWeightPct    = 70;

// Activity-based memory architecture: 10 banks (COMMON + 9 activities) x 10 slots = 100 memories
// Each bank's 10 slots map 1-to-1 to Fn+1..9, 0 on the RUN screen.
static constexpr uint8_t  kMemoryChapters        = 10;
static constexpr uint8_t  kMemorySlotsPerChapter = 10;
static constexpr uint8_t  kTotalMemories         = kMemoryChapters * kMemorySlotsPerChapter;

enum class ActivityBank : uint8_t {
    Common = 0,
    Pota,
    Sota,
    FieldDay,
    Cwt,
    Sweepstakes,
    DxContest,
    Ragchew,
    User1,
    User2
};

inline const char* activityBankName(uint8_t bank) {
    switch (static_cast<ActivityBank>(bank)) {
        case ActivityBank::Common:      return "COMMON";
        case ActivityBank::Pota:        return "POTA";
        case ActivityBank::Sota:        return "SOTA";
        case ActivityBank::FieldDay:    return "FD";
        case ActivityBank::Cwt:         return "CWT";
        case ActivityBank::Sweepstakes: return "SS";
        case ActivityBank::DxContest:   return "DX";
        case ActivityBank::Ragchew:     return "RAG";
        case ActivityBank::User1:       return "USR1";
        case ActivityBank::User2:       return "USR2";
        default:                        return "COMMON";
    }
}

// Audio parameters shared by decoder and ring buffer
static constexpr uint32_t kAudioSampleRate = 8000;
static constexpr uint16_t kAudioFrameSamples = 48; // 6 ms per frame

// Firmware version (overridden in CI/release builds via -DAPP_VERSION="\"vYYYY.WW\"")
#ifndef APP_VERSION
#define APP_VERSION "v2026.52"
#endif

// Station identity (override locally via -DSTATION_CALLSIGN="\"YOURCALL\"")
#ifndef STATION_CALLSIGN
#define STATION_CALLSIGN "N0CALL"
#endif
static constexpr const char* kStationCallsign = STATION_CALLSIGN;

// SD storage paths
static constexpr const char* kPathConfigDir   = "/cw_config";
static constexpr const char* kPathMemories    = "/cw_config/memories.json";
static constexpr const char* kPathRingDir     = "/cw_ring";
static constexpr const char* kPathLogsDir     = "/cw_logs";
static constexpr const char* kPathAdifLog     = "/cw_logs/logbook.adi";

}  // namespace cw
