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

// Island Keyer II memory architecture: 4 chapters x 14 slots = 56 memories
static constexpr uint8_t  kMemoryChapters  = 4;
static constexpr uint8_t  kMemorySlotsPerChapter = 14;
static constexpr uint8_t  kTotalMemories   = kMemoryChapters * kMemorySlotsPerChapter;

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
