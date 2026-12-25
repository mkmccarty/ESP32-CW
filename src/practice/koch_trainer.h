#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "keyer/keyer_engine.h"

namespace cw {

enum class KochOrder : uint8_t {
    Arrl = 0,
    Lcwo,
    Licw,
    Count
};

inline const char* kochOrderName(KochOrder order) {
    switch (order) {
        case KochOrder::Lcwo: return "LCWO";
        case KochOrder::Licw: return "LICW";
        default:              return "ARRL";
    }
}

struct KochOrderStats {
    uint8_t  stage            = 2;     // 2..40 unlocked characters
    uint16_t correct          = 0;     // Correct guesses in current stage
    uint16_t attempts         = 0;     // Total attempts in current stage
    uint32_t totalPracticeSec = 0;     // Cumulative practice time across sessions
};

struct KochProgress {
    KochOrder      order       = KochOrder::Arrl;
    uint8_t        wpm         = 20;     // Character speed (5..50 WPM)
    bool           trioMode    = false;  // 3-character TRIO group mode
    bool           focusTwoNew = false;  // 2-newest-characters focus drill
    KochOrderStats stats[static_cast<size_t>(KochOrder::Count)];
};

enum class KochFeedback : uint8_t {
    None = 0,
    Correct,
    Wrong
};

class KochTrainer {
public:
    static constexpr uint8_t  kMinStage            = 2;
    static constexpr uint8_t  kMaxStage            = 40;
    static constexpr uint16_t kMinAttemptsToUnlock = 10;
    static constexpr uint8_t  kUnlockAccuracyPct   = 90;
    static constexpr uint16_t kMissToneHz          = 220;
    static constexpr uint16_t kMissToneMs          = 320;
    static constexpr uint32_t kCorrectDelayMs      = 650;
    static constexpr uint32_t kWrongDelayMs        = 2000;
    static constexpr uint8_t  kTrioLen             = 3;

    KochTrainer();

    // Load / export persisted progress
    void loadProgress(const KochProgress& prog);
    KochProgress exportProgress(uint32_t nowMs) const;

    // Seed PRNG (call with hardware entropy on ESP32)
    void seed(uint32_t s);

    // Enter / exit Koch Trainer tab (automatically mutes rig keying; does NOT auto-start drill)
    void setActive(bool active, uint32_t nowMs, KeyerEngine& keyer);
    bool isActive() const { return active_; }

    // Explicit drill Start / Stop controls
    void start(uint32_t nowMs, KeyerEngine& keyer);
    void stop(uint32_t nowMs, KeyerEngine& keyer);
    bool isRunning() const { return running_; }

    // Drill actions
    void playCurrent(KeyerEngine& keyer);
    void nextChar(KeyerEngine& keyer);
    bool submitGuess(char guess, uint32_t nowMs, KeyerEngine& keyer);
    bool unlockNextStage(uint32_t nowMs, KeyerEngine& keyer);
    void resetStats(KeyerEngine& keyer);

    // Configuration controls
    void setStage(uint8_t stage, KeyerEngine& keyer);
    void setWpm(uint8_t wpm, KeyerEngine& keyer);
    void toggleOrder(uint32_t nowMs, KeyerEngine& keyer);
    void toggleFocusTwoNew(KeyerEngine& keyer);
    void toggleTrioMode(KeyerEngine& keyer);

    // Periodic tick for auto-advancing after feedback pause
    void update(uint32_t nowMs, uint32_t nowUs, KeyerEngine& keyer);

    // State queries for DisplayUI (reflect currently selected order)
    KochOrder order() const { return prog_.order; }
    uint8_t   stage() const;
    uint8_t   wpm() const { return prog_.wpm; }
    uint16_t  correct() const;
    uint16_t  attempts() const;
    uint8_t   accuracyPct() const;
    bool      canUnlockNext() const;
    bool      focusTwoNew() const { return focusTwoNew_; }
    bool      trioMode() const { return trioMode_; }
    bool      suggestFocus() const { return suggestFocus_; }
    char      currentTarget() const { return currentTarget_; }
    char      charAt(uint8_t idx) const;
    char      nextUnlockChar() const;
    bool      isInActiveSet(char ch) const;

    // TRIO group queries (idx 0..2)
    char         groupTarget(uint8_t idx) const;
    char         groupTyped(uint8_t idx) const;
    KochFeedback groupResult(uint8_t idx) const;
    uint8_t      groupCursor() const { return groupCursor_; }

    KochFeedback lastFeedback() const { return lastFeedback_; }
    char         lastExpected() const { return lastExpected_; }
    char         lastTyped() const { return lastTyped_; }

    uint32_t sessionSeconds(uint32_t nowMs) const;
    uint32_t totalSeconds(uint32_t nowMs) const;

private:
    KochOrderStats&       curStats();
    const KochOrderStats& curStats() const;
    const char* sequence() const;
    uint32_t nextRand();
    char pickNextTarget();

    KochProgress prog_;
    bool     active_           = false;
    bool     running_          = false;
    bool     focusTwoNew_      = false;
    bool     trioMode_         = false;
    bool     suggestFocus_     = false;
    char     currentTarget_    = 'K';
    char     prevTarget_       = 0;
    uint8_t  repeatRun_        = 0;

    // TRIO 3-character group state
    char         groupTarget_[kTrioLen] = {};
    char         groupTyped_[kTrioLen]  = {};
    KochFeedback groupResult_[kTrioLen] = {};
    uint8_t      groupCursor_           = 0;
    bool         groupHadMiss_          = false;

    KochFeedback lastFeedback_ = KochFeedback::None;
    char         lastExpected_ = 0;
    char         lastTyped_    = 0;
    bool         pendingNext_  = false;
    uint32_t     nextPlayMs_   = 0;

    uint32_t sessionStartMs_   = 0;
    uint32_t rngState_         = 0xC0DE1234UL;

    // Saved keyer settings restored when exiting Koch Trainer
    bool    savedRigKeyEnabled_ = true;
    uint8_t savedWpm_           = 20;
    uint8_t savedFarnsworth_    = 0;
};

}  // namespace cw
