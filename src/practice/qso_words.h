#pragma once

#include <stdint.h>
#include <stddef.h>
#include "keyer/keyer_engine.h"

namespace cw {

static constexpr size_t kQsoWordCount = 500;

// Returns the Nth word (0..499) from the Flash-resident QSO dictionary
const char* getQsoWord(size_t index);

class PracticeEngine {
public:
    PracticeEngine();

    // Reshuffle the 500-word deck using Fisher-Yates with the given PRNG seed
    void shuffle(uint32_t seed);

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
    size_t currentPosition() const { return pos_; }
    const char* currentWord() const;
    const char* prevWordText() const;
    bool isAutoPlaying() const { return autoPlaying_; }

private:
    void applyKeyerTiming(KeyerEngine& keyer);

    uint16_t order_[kQsoWordCount] = {};
    size_t   pos_                  = 0;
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
