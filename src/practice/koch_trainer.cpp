#include "koch_trainer.h"
#include <ctype.h>

namespace cw {

namespace {

// Classic ARRL / Koch 40-symbol progression (starts with K, M, R, S, U, A...)
constexpr char kArrlSeq[41] = "KMRSUAPTLOWI.NJEF0Y,VG5/Q9ZH38B?427C1D6X";

// LCWO (LearnCWOnline) 40-symbol progression (starts with K, M, U, R, E, S...)
constexpr char kLcwoSeq[41] = "KMURESNAPTLWI.JZFOY,VG5/Q92H38B?47C1D60X";

}  // namespace

KochTrainer::KochTrainer() {
    currentTarget_ = charAt(0);
}

const char* KochTrainer::sequence() const {
    return (prog_.order == KochOrder::Lcwo) ? kLcwoSeq : kArrlSeq;
}

uint32_t KochTrainer::nextRand() {
    uint32_t x = rngState_;
    if (x == 0) x = 0x9E3779B9UL;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return x;
}

void KochTrainer::seed(uint32_t s) {
    rngState_ = (s != 0) ? s : 0xA5A55A5AUL;
}

void KochTrainer::loadProgress(const KochProgress& prog) {
    prog_ = prog;
    if (prog_.stage < kMinStage) prog_.stage = kMinStage;
    if (prog_.stage > kMaxStage) prog_.stage = kMaxStage;
    if (prog_.wpm < kMinWpm) prog_.wpm = kMinWpm;
    if (prog_.wpm > 50) prog_.wpm = 50;
    if (prog_.correct > prog_.attempts) prog_.correct = prog_.attempts;
    currentTarget_ = charAt(0);
}

KochProgress KochTrainer::exportProgress(uint32_t nowMs) const {
    KochProgress p = prog_;
    p.totalPracticeSec = totalSeconds(nowMs);
    return p;
}

char KochTrainer::charAt(uint8_t idx) const {
    if (idx >= kMaxStage) idx = kMaxStage - 1;
    return sequence()[idx];
}

char KochTrainer::nextUnlockChar() const {
    if (prog_.stage >= kMaxStage) return 0;
    return sequence()[prog_.stage];
}

bool KochTrainer::isInActiveSet(char ch) const {
    char c = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    uint8_t stg = (prog_.stage < kMinStage) ? kMinStage : prog_.stage;
    uint8_t startIdx = (focusTwoNew_ || stg == kMinStage) ? static_cast<uint8_t>(stg - 2) : 0;
    for (uint8_t i = startIdx; i < stg; ++i) {
        if (charAt(i) == c) return true;
    }
    return false;
}

uint8_t KochTrainer::accuracyPct() const {
    if (prog_.attempts == 0) return 0;
    return static_cast<uint8_t>((static_cast<uint32_t>(prog_.correct) * 100UL) / prog_.attempts);
}

bool KochTrainer::canUnlockNext() const {
    return prog_.stage < kMaxStage &&
           prog_.attempts >= kMinAttemptsToUnlock &&
           accuracyPct() >= kUnlockAccuracyPct;
}

uint32_t KochTrainer::sessionSeconds(uint32_t nowMs) const {
    if (!active_) return 0;
    return static_cast<uint32_t>(nowMs - sessionStartMs_) / 1000UL;
}

uint32_t KochTrainer::totalSeconds(uint32_t nowMs) const {
    return prog_.totalPracticeSec + sessionSeconds(nowMs);
}

char KochTrainer::pickNextTarget() {
    uint8_t stg = prog_.stage;
    if (stg < kMinStage) stg = kMinStage;

    char picked = charAt(0);
    for (int tries = 0; tries < 6; ++tries) {
        if (focusTwoNew_ || stg == kMinStage) {
            // Focus drill: strictly the two newest characters
            uint8_t offset = static_cast<uint8_t>(nextRand() & 1U);
            picked = charAt(static_cast<uint8_t>(stg - 2 + offset));
        } else {
            // Standard Koch weighting: 45% newest two chars, 55% entire unlocked pool
            if ((nextRand() % 100U) < 45U) {
                uint8_t offset = static_cast<uint8_t>(nextRand() & 1U);
                picked = charAt(static_cast<uint8_t>(stg - 2 + offset));
            } else {
                picked = charAt(static_cast<uint8_t>(nextRand() % stg));
            }
        }
        if (picked != prevTarget_ || repeatRun_ < 1) {
            break;
        }
    }

    if (picked == prevTarget_) {
        repeatRun_++;
    } else {
        prevTarget_ = picked;
        repeatRun_  = 0;
    }
    return picked;
}

void KochTrainer::setActive(bool active, uint32_t nowMs, KeyerEngine& keyer) {
    if (active == active_) return;
    active_ = active;

    if (active_) {
        KeyerSettings ks = keyer.settings();
        savedRigKeyEnabled_ = ks.keyRigEnabled;
        savedWpm_           = ks.wpm;
        savedFarnsworth_    = ks.farnsworthWpm;

        ks.keyRigEnabled = false;  // Safety: never key the physical rig during Koch drills
        ks.wpm           = prog_.wpm;
        ks.farnsworthWpm = 0;      // Classic Koch: full character speed, single-character drill
        keyer.stopAll();
        keyer.setSettings(ks);

        sessionStartMs_ = nowMs;
        lastFeedback_   = KochFeedback::None;
        pendingNext_    = false;
        nextChar(keyer);
    } else {
        // Bank elapsed session seconds into cumulative total
        uint32_t elapsedSec = static_cast<uint32_t>(nowMs - sessionStartMs_) / 1000UL;
        prog_.totalPracticeSec += elapsedSec;
        pendingNext_ = false;

        keyer.stopAll();
        KeyerSettings ks = keyer.settings();
        ks.keyRigEnabled = savedRigKeyEnabled_;
        ks.wpm           = savedWpm_;
        ks.farnsworthWpm = savedFarnsworth_;
        keyer.setSettings(ks);
    }
}

void KochTrainer::playCurrent(KeyerEngine& keyer) {
    if (!active_) return;
    keyer.clearTxQueue();
    keyer.enqueueChar(currentTarget_);
}

void KochTrainer::nextChar(KeyerEngine& keyer) {
    currentTarget_ = pickNextTarget();
    pendingNext_   = false;
    if (active_) {
        playCurrent(keyer);
    }
}

bool KochTrainer::submitGuess(char guess, uint32_t nowMs, KeyerEngine& keyer) {
    if (!active_) return false;
    char g = static_cast<char>(toupper(static_cast<unsigned char>(guess)));
    if (!isInActiveSet(g)) return false;
    bool ok = (g == currentTarget_);

    prog_.attempts++;
    if (ok) {
        prog_.correct++;
    } else {
        keyer.stopAll();
        keyer.playAlertTone(kMissToneHz, kMissToneMs, true);
    }

    lastExpected_ = currentTarget_;
    lastTyped_    = g;
    lastFeedback_ = ok ? KochFeedback::Correct : KochFeedback::Wrong;

    // Suggest 2-new focus drill if accuracy drops below 80% after 6+ attempts
    suggestFocus_ = (!focusTwoNew_ && prog_.stage > kMinStage &&
                     prog_.attempts >= 6 && accuracyPct() < 80);

    // Queue next character after feedback pause (2s after buzz on miss)
    pendingNext_ = true;
    nextPlayMs_  = ok ? (nowMs + kCorrectDelayMs) : (nowMs + kMissToneMs + kWrongDelayMs);
    return ok;
}

bool KochTrainer::unlockNextStage(uint32_t nowMs, KeyerEngine& keyer) {
    if (!canUnlockNext()) return false;
    prog_.stage++;
    prog_.correct  = 0;
    prog_.attempts = 0;
    focusTwoNew_   = false;
    suggestFocus_  = false;
    lastFeedback_  = KochFeedback::None;
    pendingNext_   = false;
    (void)nowMs;
    nextChar(keyer);
    return true;
}

void KochTrainer::resetStats(KeyerEngine& keyer) {
    prog_.correct  = 0;
    prog_.attempts = 0;
    suggestFocus_  = false;
    lastFeedback_  = KochFeedback::None;
    pendingNext_   = false;
    if (active_) {
        nextChar(keyer);
    }
}

void KochTrainer::setStage(uint8_t stage, KeyerEngine& keyer) {
    if (stage < kMinStage) stage = kMinStage;
    if (stage > kMaxStage) stage = kMaxStage;
    if (stage == prog_.stage) return;
    prog_.stage    = stage;
    prog_.correct  = 0;
    prog_.attempts = 0;
    suggestFocus_  = false;
    lastFeedback_  = KochFeedback::None;
    pendingNext_   = false;
    if (prog_.stage <= kMinStage) focusTwoNew_ = false;
    if (active_) {
        nextChar(keyer);
    }
}

void KochTrainer::setWpm(uint8_t wpm, KeyerEngine& keyer) {
    if (wpm < kMinWpm) wpm = kMinWpm;
    if (wpm > 50) wpm = 50;
    prog_.wpm = wpm;
    if (active_) {
        KeyerSettings ks = keyer.settings();
        ks.wpm = prog_.wpm;
        keyer.setSettings(ks);
    }
}

void KochTrainer::toggleOrder(KeyerEngine& keyer) {
    prog_.order    = (prog_.order == KochOrder::Arrl) ? KochOrder::Lcwo : KochOrder::Arrl;
    prog_.correct  = 0;
    prog_.attempts = 0;
    suggestFocus_  = false;
    lastFeedback_  = KochFeedback::None;
    pendingNext_   = false;
    if (active_) {
        nextChar(keyer);
    }
}

void KochTrainer::toggleFocusTwoNew(KeyerEngine& keyer) {
    if (prog_.stage <= kMinStage) {
        focusTwoNew_ = false;
        return;
    }
    focusTwoNew_  = !focusTwoNew_;
    suggestFocus_ = false;
    if (active_) {
        nextChar(keyer);
    }
}

void KochTrainer::update(uint32_t nowMs, uint32_t /*nowUs*/, KeyerEngine& keyer) {
    if (!active_ || !pendingNext_) return;
    if (static_cast<int32_t>(nowMs - nextPlayMs_) >= 0) {
        nextChar(keyer);
    }
}

}  // namespace cw
