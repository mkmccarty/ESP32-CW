#pragma once

#include <stdint.h>
#include <stddef.h>
#include "keyer/keyer_engine.h"

namespace cw {

static constexpr size_t kQsoWordCount = 500;

enum class PracticeMode : uint8_t {
    Words = 0,
    Pota,
    Sota,
    FieldDay,
    Cwt,
    Sweepstakes,
    DxContest,
    Callsigns,
    Ragchew,
    Count
};

inline const char* practiceModeName(PracticeMode m) {
    switch (m) {
        case PracticeMode::Words:       return "WORDS";
        case PracticeMode::Pota:        return "POTA";
        case PracticeMode::Sota:        return "SOTA";
        case PracticeMode::FieldDay:    return "FD";
        case PracticeMode::Cwt:         return "CWT";
        case PracticeMode::Sweepstakes: return "SS";
        case PracticeMode::DxContest:   return "DX";
        case PracticeMode::Callsigns:   return "CALLS";
        case PracticeMode::Ragchew:     return "RAG";
        default:                        return "WORDS";
    }
}

// Returns the Nth word (0..499) from the Flash-resident QSO dictionary
const char* getQsoWord(size_t index);

class PracticeEngine {
public:
    static constexpr size_t kTxHistorySize = 32;
    static constexpr size_t kMaxTxTextLen  = 64;

    PracticeEngine();

    // Reshuffle the 500-word deck / reseed POTA & SOTA generator
    void shuffle(uint32_t seed);

    // Switch between WORDS, POTA, and SOTA practice modes
    void setMode(PracticeMode mode, KeyerEngine& keyer);
    void cycleMode(KeyerEngine& keyer);
    PracticeMode mode() const { return mode_; }

    // Activate / deactivate practice mode (automatically saves & mutes rig key output!)
    void setActive(bool active, KeyerEngine& keyer);
    bool isActive() const { return active_; }

    // Navigation & playback controls
    void playCurrent(KeyerEngine& keyer);
    void nextWord(KeyerEngine& keyer);
    void prevWord(KeyerEngine& keyer);
    void toggleAutoPlay(KeyerEngine& keyer);
    void stop(KeyerEngine& keyer);

    // Practice settings
    void setWpm(uint8_t wpm, KeyerEngine& keyer);
    uint8_t wpm() const { return practiceWpm_; }

    void setFarnsworth(bool enabled, KeyerEngine& keyer);
    bool farnsworth() const { return farnsworth_; }
    uint8_t effectiveCharWpm() const;

    void setAutoAdvance(bool enabled) { autoAdvance_ = enabled; }
    bool autoAdvance() const { return autoAdvance_; }

    void setRevealWord(bool reveal) { revealWord_ = reveal; }
    bool revealWord() const { return revealWord_; }

    void setGapMs(uint16_t ms) { wordGapMs_ = ms; }
    uint16_t gapMs() const { return wordGapMs_; }

    // Periodic tick for auto-advance playback
    void update(uint32_t nowMs, uint32_t nowUs, KeyerEngine& keyer);

    // Current state queries for UI
    size_t currentPosition() const;
    size_t totalItems() const;
    const char* currentWord() const;
    const char* prevWordText() const;
    bool isAutoPlaying() const { return autoPlaying_; }

private:
    void applyKeyerTiming(KeyerEngine& keyer);
    uint32_t nextRand();
    void generateTransaction(PracticeMode mode, char* outBuf, size_t outSize);
    void generateCallsign(char* outBuf, size_t outSize);
    void generateDxCallsign(char* outBuf, size_t outSize, unsigned& outZone);
    void resetTxHistory();

    PracticeMode mode_             = PracticeMode::Words;
    uint32_t     rng_              = 0x6C4D55A1UL;

    uint16_t order_[kQsoWordCount] = {};
    size_t   pos_                  = 0;

    // History buffer for generated POTA/SOTA exchanges (supports Left/Right repeat)
    char     txHist_[kTxHistorySize][kMaxTxTextLen] = {};
    size_t   txCount_              = 0;  // Number of generated items in history (1..kTxHistorySize)
    size_t   txCursor_             = 0;  // Active index (0..txCount_-1)
    size_t   txSeqNum_             = 1;  // Display sequence counter

    uint8_t  practiceWpm_          = 20;
    uint16_t wordGapMs_            = 1600;
    bool     active_               = false;
    bool     farnsworth_           = false;
    bool     autoAdvance_          = true;
    bool     autoPlaying_          = false;
    bool     revealWord_           = true;

    // Saved normal-operation settings restored on exit
    uint8_t  savedKeyerWpm_        = 20;
    bool     savedRigKeyEnabled_   = true;

    bool     wasSending_           = false;
    uint32_t lastDoneMs_           = 0;
};

}  // namespace cw
