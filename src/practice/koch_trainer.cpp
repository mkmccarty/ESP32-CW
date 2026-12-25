#include "koch_trainer.h"
#include <ctype.h>

namespace cw {

namespace {

// Classic ARRL / Koch 40-symbol progression (starts with K, M, R, S, U, A...)
constexpr char kArrlSeq[41] = "KMRSUAPTLOWI.NJEF0Y,VG5/Q9ZH38B?427C1D6X";

// LCWO (LearnCWOnline) 40-symbol progression (starts with K, M, U, R, E, S...)
constexpr char kLcwoSeq[41] = "KMURESNAPTLWI.JZFOY,VG5/Q92H38B?47C1D60X";

// Long Island CW Club (LICW) letter progression + digits & punctuation (40 symbols)
constexpr char kLicwSeq[41] = "REATINPGSLCDHOFUWBKMYQXVZJ1234567890.,/?";

}  // namespace

KochTrainer::KochTrainer() {
    currentTarget_ = charAt(0);
}

KochOrderStats& KochTrainer::curStats() {
    uint8_t idx = static_cast<uint8_t>(prog_.order);
    if (idx >= static_cast<uint8_t>(KochOrder::Count)) idx = 0;
    return prog_.stats[idx];
}

const KochOrderStats& KochTrainer::curStats() const {
    uint8_t idx = static_cast<uint8_t>(prog_.order);
    if (idx >= static_cast<uint8_t>(KochOrder::Count)) idx = 0;
    return prog_.stats[idx];
}

uint8_t KochTrainer::stage() const {
    return curStats().stage;
}

uint16_t KochTrainer::correct() const {
    return curStats().correct;
}

uint16_t KochTrainer::attempts() const {
    return curStats().attempts;
}

const char* KochTrainer::sequence() const {
    switch (prog_.order) {
        case KochOrder::Lcwo: return kLcwoSeq;
        case KochOrder::Licw: return kLicwSeq;
        default:              return kArrlSeq;
    }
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
    if (static_cast<uint8_t>(prog_.order) >= static_cast<uint8_t>(KochOrder::Count)) {
        prog_.order = KochOrder::Arrl;
    }
    if (prog_.wpm < kMinWpm) prog_.wpm = kMinWpm;
    if (prog_.wpm > 50) prog_.wpm = 50;
    for (size_t i = 0; i < static_cast<size_t>(KochOrder::Count); ++i) {
        KochOrderStats& st = prog_.stats[i];
        if (st.stage < kMinStage) st.stage = kMinStage;
        if (st.stage > kMaxStage) st.stage = kMaxStage;
        if (st.correct > st.attempts) st.correct = st.attempts;
    }
    trioMode_      = prog_.trioMode;
    focusTwoNew_   = (curStats().stage > kMinStage) ? prog_.focusTwoNew : false;
    currentTarget_ = charAt(0);
}

KochProgress KochTrainer::exportProgress(uint32_t nowMs) const {
    KochProgress p = prog_;
    p.trioMode    = trioMode_;
    p.focusTwoNew = focusTwoNew_;
    uint8_t idx = static_cast<uint8_t>(p.order);
    if (idx < static_cast<uint8_t>(KochOrder::Count)) {
        p.stats[idx].totalPracticeSec = totalSeconds(nowMs);
    }
    return p;
}

char KochTrainer::charAt(uint8_t idx) const {
    if (idx >= kMaxStage) idx = kMaxStage - 1;
    return sequence()[idx];
}

char KochTrainer::nextUnlockChar() const {
    uint8_t stg = curStats().stage;
    if (stg >= kMaxStage) return 0;
    return sequence()[stg];
}

bool KochTrainer::isInActiveSet(char ch) const {
    char c = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    uint8_t stg = curStats().stage;
    if (stg < kMinStage) stg = kMinStage;
    uint8_t startIdx = (focusTwoNew_ || stg == kMinStage) ? static_cast<uint8_t>(stg - 2) : 0;
    for (uint8_t i = startIdx; i < stg; ++i) {
        if (charAt(i) == c) return true;
    }
    return false;
}

uint8_t KochTrainer::accuracyPct() const {
    const KochOrderStats& st = curStats();
    if (st.attempts == 0) return 0;
    return static_cast<uint8_t>((static_cast<uint32_t>(st.correct) * 100UL) / st.attempts);
}

bool KochTrainer::canUnlockNext() const {
    const KochOrderStats& st = curStats();
    return st.stage < kMaxStage &&
           st.attempts >= kMinAttemptsToUnlock &&
           accuracyPct() >= kUnlockAccuracyPct;
}

uint32_t KochTrainer::sessionSeconds(uint32_t nowMs) const {
    if (!active_ || !running_) return 0;
    return static_cast<uint32_t>(nowMs - sessionStartMs_) / 1000UL;
}

uint32_t KochTrainer::totalSeconds(uint32_t nowMs) const {
    return curStats().totalPracticeSec + sessionSeconds(nowMs);
}

char KochTrainer::pickNextTarget() {
    uint8_t stg = curStats().stage;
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

        // Stay paused on tab entry until user explicitly presses Start
        running_      = false;
        lastFeedback_ = KochFeedback::None;
        pendingNext_  = false;
    } else {
        // Bank any running session time before leaving the tab
        stop(nowMs, keyer);

        KeyerSettings ks = keyer.settings();
        ks.keyRigEnabled = savedRigKeyEnabled_;
        ks.wpm           = savedWpm_;
        ks.farnsworthWpm = savedFarnsworth_;
        keyer.setSettings(ks);
    }
}

void KochTrainer::start(uint32_t nowMs, KeyerEngine& keyer) {
    if (!active_ || running_) return;
    running_        = true;
    sessionStartMs_ = nowMs;
    lastFeedback_   = KochFeedback::None;
    pendingNext_    = false;
    nextChar(keyer);
}

void KochTrainer::stop(uint32_t nowMs, KeyerEngine& keyer) {
    if (running_) {
        uint32_t elapsedSec = static_cast<uint32_t>(nowMs - sessionStartMs_) / 1000UL;
        curStats().totalPracticeSec += elapsedSec;
        running_ = false;
    }
    pendingNext_ = false;
    keyer.stopAll();
}

char KochTrainer::groupTarget(uint8_t idx) const {
    return (idx < kTrioLen) ? groupTarget_[idx] : 0;
}

char KochTrainer::groupTyped(uint8_t idx) const {
    return (idx < kTrioLen) ? groupTyped_[idx] : 0;
}

KochFeedback KochTrainer::groupResult(uint8_t idx) const {
    return (idx < kTrioLen) ? groupResult_[idx] : KochFeedback::None;
}

void KochTrainer::playCurrent(KeyerEngine& keyer) {
    if (!active_ || !running_) return;
    keyer.clearTxQueue();
    if (trioMode_) {
        for (uint8_t i = 0; i < kTrioLen; ++i) {
            keyer.enqueueChar(groupTarget_[i]);
        }
    } else {
        keyer.enqueueChar(currentTarget_);
    }
}

void KochTrainer::nextChar(KeyerEngine& keyer) {
    if (trioMode_) {
        for (uint8_t i = 0; i < kTrioLen; ++i) {
            groupTarget_[i] = pickNextTarget();
            groupTyped_[i]  = 0;
            groupResult_[i] = KochFeedback::None;
        }
        groupCursor_   = 0;
        groupHadMiss_  = false;
        currentTarget_ = groupTarget_[0];
    } else {
        currentTarget_ = pickNextTarget();
    }
    pendingNext_ = false;
    if (active_ && running_) {
        playCurrent(keyer);
    }
}

bool KochTrainer::submitGuess(char guess, uint32_t nowMs, KeyerEngine& keyer) {
    if (!active_ || !running_ || pendingNext_) return false;
    char g = static_cast<char>(toupper(static_cast<unsigned char>(guess)));
    if (!isInActiveSet(g)) return false;

    KochOrderStats& st = curStats();

    if (trioMode_) {
        if (groupCursor_ >= kTrioLen) return false;
        uint8_t idx = groupCursor_++;
        char expected = groupTarget_[idx];
        bool ok = (g == expected);

        st.attempts++;
        if (ok) {
            st.correct++;
        } else {
            groupHadMiss_ = true;
            keyer.stopAll();
            keyer.playAlertTone(kMissToneHz, kMissToneMs, true);
        }

        groupTyped_[idx]  = g;
        groupResult_[idx] = ok ? KochFeedback::Correct : KochFeedback::Wrong;
        lastExpected_     = expected;
        lastTyped_        = g;
        lastFeedback_     = ok ? KochFeedback::Correct : KochFeedback::Wrong;
        suggestFocus_     = (!focusTwoNew_ && st.stage > kMinStage &&
                             st.attempts >= 6 && accuracyPct() < 80);

        if (groupCursor_ >= kTrioLen) {
            pendingNext_ = true;
            nextPlayMs_  = groupHadMiss_
                ? (nowMs + kMissToneMs + kWrongDelayMs)
                : (nowMs + kCorrectDelayMs);
        }
        return ok;
    }

    bool ok = (g == currentTarget_);
    st.attempts++;
    if (ok) {
        st.correct++;
    } else {
        keyer.stopAll();
        keyer.playAlertTone(kMissToneHz, kMissToneMs, true);
    }

    lastExpected_ = currentTarget_;
    lastTyped_    = g;
    lastFeedback_ = ok ? KochFeedback::Correct : KochFeedback::Wrong;

    // Suggest 2-new focus drill if accuracy drops below 80% after 6+ attempts
    suggestFocus_ = (!focusTwoNew_ && st.stage > kMinStage &&
                     st.attempts >= 6 && accuracyPct() < 80);

    // Queue next character after feedback pause (2s after buzz on miss)
    pendingNext_ = true;
    nextPlayMs_  = ok ? (nowMs + kCorrectDelayMs) : (nowMs + kMissToneMs + kWrongDelayMs);
    return ok;
}

bool KochTrainer::unlockNextStage(uint32_t nowMs, KeyerEngine& keyer) {
    if (!canUnlockNext()) return false;
    KochOrderStats& st = curStats();
    st.stage++;
    st.correct    = 0;
    st.attempts   = 0;
    focusTwoNew_  = false;
    suggestFocus_ = false;
    lastFeedback_ = KochFeedback::None;
    pendingNext_  = false;
    (void)nowMs;
    if (running_) {
        nextChar(keyer);
    }
    return true;
}

void KochTrainer::resetStats(KeyerEngine& keyer) {
    KochOrderStats& st = curStats();
    st.correct    = 0;
    st.attempts   = 0;
    suggestFocus_ = false;
    lastFeedback_ = KochFeedback::None;
    pendingNext_  = false;
    if (active_ && running_) {
        nextChar(keyer);
    }
}

void KochTrainer::setStage(uint8_t stage, KeyerEngine& keyer) {
    if (stage < kMinStage) stage = kMinStage;
    if (stage > kMaxStage) stage = kMaxStage;
    KochOrderStats& st = curStats();
    if (stage == st.stage) return;
    st.stage      = stage;
    st.correct    = 0;
    st.attempts   = 0;
    suggestFocus_ = false;
    lastFeedback_ = KochFeedback::None;
    pendingNext_  = false;
    if (st.stage <= kMinStage) focusTwoNew_ = false;
    if (active_ && running_) {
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

void KochTrainer::toggleOrder(uint32_t nowMs, KeyerEngine& keyer) {
    // Bank any running session time into the departing order before switching
    if (running_) {
        uint32_t elapsedSec = static_cast<uint32_t>(nowMs - sessionStartMs_) / 1000UL;
        curStats().totalPracticeSec += elapsedSec;
        sessionStartMs_ = nowMs;
    }

    uint8_t next = (static_cast<uint8_t>(prog_.order) + 1) % static_cast<uint8_t>(KochOrder::Count);
    prog_.order   = static_cast<KochOrder>(next);
    focusTwoNew_  = (curStats().stage <= kMinStage) ? false : focusTwoNew_;
    suggestFocus_ = false;
    lastFeedback_ = KochFeedback::None;
    pendingNext_  = false;
    currentTarget_ = charAt(0);
    if (active_ && running_) {
        nextChar(keyer);
    }
}

void KochTrainer::toggleFocusTwoNew(KeyerEngine& keyer) {
    if (curStats().stage <= kMinStage) {
        focusTwoNew_ = false;
        return;
    }
    focusTwoNew_  = !focusTwoNew_;
    suggestFocus_ = false;
    if (active_ && running_) {
        nextChar(keyer);
    }
}

void KochTrainer::toggleTrioMode(KeyerEngine& keyer) {
    trioMode_     = !trioMode_;
    lastFeedback_ = KochFeedback::None;
    pendingNext_  = false;
    for (uint8_t i = 0; i < kTrioLen; ++i) {
        groupTarget_[i] = 0;
        groupTyped_[i]  = 0;
        groupResult_[i] = KochFeedback::None;
    }
    groupCursor_  = 0;
    groupHadMiss_ = false;
    if (active_ && running_) {
        nextChar(keyer);
    }
}

void KochTrainer::update(uint32_t nowMs, uint32_t /*nowUs*/, KeyerEngine& keyer) {
    if (!active_ || !running_ || !pendingNext_) return;
    if (static_cast<int32_t>(nowMs - nextPlayMs_) >= 0) {
        nextChar(keyer);
    }
}

}  // namespace cw
