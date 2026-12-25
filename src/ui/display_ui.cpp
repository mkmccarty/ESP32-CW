#include "display_ui.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace cw {

namespace {

// RGB565 High-Contrast Ham Radio Dark Palette
constexpr uint16_t kColBg         = 0x0841;  // Very dark slate
constexpr uint16_t kColBarBg      = 0x18E3;  // Dark steel
constexpr uint16_t kColPanelBg    = 0x10A2;  // Subtle panel
constexpr uint16_t kColBorder     = 0x39E7;  // Muted gray-blue
constexpr uint16_t kColText       = 0xFFFF;  // White
constexpr uint16_t kColDim        = 0x9CF3;  // Light gray
constexpr uint16_t kColRxGreen    = 0x47E8;  // Crisp RX phosphor green
constexpr uint16_t kColTxAmber    = 0xFD20;  // Warm TX amber
constexpr uint16_t kColAlertRed   = 0xF800;  // TX / Recording red
constexpr uint16_t kColAccentCyan = 0x07FF;  // Active tab / highlight
constexpr uint16_t kColTabActive  = 0x03EF;  // Deep cyan

constexpr int kSettingCount = 14;

void formatMMSS(uint32_t sec, char* buf, size_t bufSize) {
    uint32_t m = (sec / 60) % 1000;
    uint32_t s = sec % 60;
    snprintf(buf, bufSize, "%02u:%02u", static_cast<unsigned>(m), static_cast<unsigned>(s));
}

}  // namespace

DisplayUI::DisplayUI(IDisplay& display, KeyerEngine& keyer, MemoryBank& memories,
                     PracticeEngine& practice, KochTrainer& koch, ISystemInfo& sys)
    : display_(display), keyer_(keyer), memories_(memories),
      practice_(practice), koch_(koch), sys_(sys) {}

void DisplayUI::setLogTriggerCallback(VoidCallback cb, void* userCtx) {
    logCb_  = cb;
    logCtx_ = userCtx;
}

void DisplayUI::setClearSessionCallback(VoidCallback cb, void* userCtx) {
    clearCb_  = cb;
    clearCtx_ = userCtx;
}

void DisplayUI::setSettingsChangedCallback(VoidCallback cb, void* userCtx) {
    settingsCb_  = cb;
    settingsCtx_ = userCtx;
}

void DisplayUI::setMemoriesChangedCallback(VoidCallback cb, void* userCtx) {
    memoriesCb_  = cb;
    memoriesCtx_ = userCtx;
}

void DisplayUI::setKochChangedCallback(VoidCallback cb, void* userCtx) {
    kochCb_  = cb;
    kochCtx_ = userCtx;
}

void DisplayUI::setGpsOverrideCallback(void (*cb)(bool, const char*, uint8_t, void*), void* userCtx) {
    gpsOverrideCb_  = cb;
    gpsOverrideCtx_ = userCtx;
}

void DisplayUI::setStationConfigCallback(void (*cb)(const char*, uint8_t, void*), void* userCtx) {
    stationConfigCb_  = cb;
    stationConfigCtx_ = userCtx;
}

void DisplayUI::setActiveTabChangedCallback(void (*cb)(UiTab, void*), void* userCtx) {
    tabChangedCb_  = cb;
    tabChangedCtx_ = userCtx;
}

void DisplayUI::setActiveBank(uint8_t bank) {
    memChapter_ = (bank < kMemoryChapters) ? bank : 0;
    if (memSlot_ >= kMemorySlotsPerChapter) memSlot_ = 0;
}

void DisplayUI::setActiveTab(UiTab tab) {
    if (static_cast<uint8_t>(tab) >= static_cast<uint8_t>(UiTab::Count)) {
        tab = UiTab::Run;
    }
    if (!gpsAvailable_ && tab == UiTab::Gps) {
        tab = UiTab::Run;
    }
    if (tab == activeTab_) return;

    UiTab prev = activeTab_;
    activeTab_ = tab;
    if (prev == UiTab::Practice && activeTab_ != UiTab::Practice) {
        practice_.setActive(false, keyer_);
    }
    if (prev == UiTab::Koch && activeTab_ != UiTab::Koch) {
        koch_.setActive(false, sys_.millisNow(), keyer_);
        notifyKochChanged();
    }
    if (activeTab_ == UiTab::Practice) {
        practice_.setActive(true, keyer_);
    } else if (activeTab_ == UiTab::Koch) {
        memories_.stopBeacon();
        koch_.setActive(true, sys_.millisNow(), keyer_);
    }
}

void DisplayUI::setGpsAvailable(bool available) {
    gpsAvailable_ = available;
    if (!gpsAvailable_ && activeTab_ == UiTab::Gps) {
        activeTab_ = UiTab::Run;
    }
}

void DisplayUI::notifySettingsChanged() {
    if (settingsCb_) settingsCb_(settingsCtx_);
}

void DisplayUI::notifyMemoriesChanged() {
    if (memoriesCb_) memoriesCb_(memoriesCtx_);
}

void DisplayUI::notifyStationConfigChanged() {
    if (stationConfigCb_) {
        stationConfigCb_(memories_.stationCallsign(), memChapter_, stationConfigCtx_);
    }
}

void DisplayUI::notifyKochChanged() {
    if (kochCb_) kochCb_(kochCtx_);
}

void DisplayUI::notifyActiveTabChanged() {
    if (tabChangedCb_) tabChangedCb_(activeTab_, tabChangedCtx_);
}

void DisplayUI::setStatusToast(const char* msg, uint32_t durationMs) {
    if (!msg) return;
    snprintf(toastMsg_, sizeof(toastMsg_), "%s", msg);
    toastUntilMs_ = sys_.millisNow() + durationMs;
}

void DisplayUI::appendLineChar(bool isTx, char c) {
    if (c == '\r') return;
    if (lineCount_ == 0 || lines_[lineCount_ - 1].isTx != isTx || c == '\n' ||
        lines_[lineCount_ - 1].len >= kLogLineChars) {
        if (lineCount_ < kLogLines) {
            lineCount_++;
        } else {
            for (size_t i = 1; i < kLogLines; ++i) {
                lines_[i - 1] = lines_[i];
            }
        }
        CwLine& ln = lines_[lineCount_ - 1];
        ln.isTx = isTx;
        ln.len = 0;
        ln.text[0] = '\0';
        if (c == '\n') return;
    }

    CwLine& ln = lines_[lineCount_ - 1];
    if (ln.len < kLogLineChars) {
        ln.text[ln.len++] = c;
        ln.text[ln.len] = '\0';
    }
}

void DisplayUI::appendRxChar(char c) {
    appendLineChar(false, c);
}

void DisplayUI::appendTxChar(char c) {
    appendLineChar(true, c);
}

void DisplayUI::clearCwScreen() {
    lineCount_ = 0;
    for (size_t i = 0; i < kLogLines; ++i) {
        lines_[i].len = 0;
        lines_[i].text[0] = '\0';
    }
}

void DisplayUI::handleInput(const InputEvent& ev) {
    if (ev.action == NavAction::None) return;

    // If editing a memory, recording with paddles, or editing manual QTH, route directly
    if (memEditActive_ || memories_.isRecordingPaddle()) {
        handleMemoriesInput(ev);
        return;
    }
    if (qthEditActive_) {
        handleGpsInput(ev);
        return;
    }
    if (callEditActive_) {
        handleKeyerSetupInput(ev);
        return;
    }

    // Global shortcuts available from any view
    if (ev.action == NavAction::TabNext) {
        UiTab nextTab = activeTab_;
        do {
            uint8_t next = (static_cast<uint8_t>(nextTab) + 1) % static_cast<uint8_t>(UiTab::Count);
            nextTab = static_cast<UiTab>(next);
        } while (!gpsAvailable_ && nextTab == UiTab::Gps);
        setActiveTab(nextTab);
        notifyActiveTabChanged();
        return;
    }
    if (ev.action == NavAction::WpmUp) {
        if (activeTab_ == UiTab::Practice) {
            practice_.setWpm(practice_.wpm() + 1, keyer_);
        } else if (activeTab_ == UiTab::Koch) {
            koch_.setWpm(koch_.wpm() + 1, keyer_);
            notifyKochChanged();
        } else {
            KeyerSettings s = keyer_.settings();
            if (s.wpm < kMaxWpm) s.wpm++;
            keyer_.setSettings(s);
            notifySettingsChanged();
        }
        return;
    }
    if (ev.action == NavAction::WpmDown) {
        if (activeTab_ == UiTab::Practice) {
            if (practice_.wpm() > kMinWpm) practice_.setWpm(practice_.wpm() - 1, keyer_);
        } else if (activeTab_ == UiTab::Koch) {
            if (koch_.wpm() > kMinWpm) {
                koch_.setWpm(koch_.wpm() - 1, keyer_);
                notifyKochChanged();
            }
        } else {
            KeyerSettings s = keyer_.settings();
            if (s.wpm > kMinWpm) s.wpm--;
            keyer_.setSettings(s);
            notifySettingsChanged();
        }
        return;
    }
    if (ev.action == NavAction::StopTx) {
        if (activeTab_ == UiTab::Koch && koch_.isRunning()) {
            koch_.stop(sys_.millisNow(), keyer_);
            notifyKochChanged();
            setStatusToast("KOCH STOPPED", 1000);
            return;
        }
        practice_.stop(keyer_);
        memories_.stopBeacon();
        keyer_.stopAll();
        setStatusToast("TX / PRACTICE STOPPED", 1200);
        return;
    }
    if (ev.action == NavAction::TuneToggle) {
        KeyerSettings s = keyer_.settings();
        s.mode = (s.mode == KeyerMode::Tune) ? KeyerMode::IambicB : KeyerMode::Tune;
        keyer_.setSettings(s);
        return;
    }
    if (ev.action == NavAction::ToggleMic) {
        decoderSettings_.enabled = !decoderSettings_.enabled;
        notifySettingsChanged();
        setStatusToast(decoderSettings_.enabled ? "MIC LISTEN: ON" : "MIC LISTEN: OFF", 1200);
        return;
    }
    if (ev.action == NavAction::CycleActivity) {
        memChapter_ = (memChapter_ + 1) % kMemoryChapters;
        notifyStationConfigChanged();
        char msg[32];
        snprintf(msg, sizeof(msg), "BANK: %s (Fn+1..0)", activityBankName(memChapter_));
        setStatusToast(msg, 1300);
        return;
    }
    if (ev.action == NavAction::PlayMemory) {
        uint8_t slotInCh = static_cast<uint8_t>(ev.ch);
        uint8_t idx = MemoryBank::toIndex(memChapter_, slotInCh);
        uint8_t fnKey = (slotInCh == 9) ? 0 : static_cast<uint8_t>(slotInCh + 1);
        memories_.stopBeacon();
        if (memories_.playSlot(idx, keyer_)) {
            char msg[32];
            snprintf(msg, sizeof(msg), "TX %s-%u (M%02u)",
                     activityBankName(memChapter_),
                     static_cast<unsigned>(fnKey),
                     static_cast<unsigned>(idx + 1));
            setStatusToast(msg, 900);
        } else {
            char msg[32];
            snprintf(msg, sizeof(msg), "%s-%u EMPTY",
                     activityBankName(memChapter_),
                     static_cast<unsigned>(fnKey));
            setStatusToast(msg, 900);
        }
        return;
    }
    if (ev.action == NavAction::ClearSession) {
        clearCwScreen();
        if (clearCb_) {
            clearCb_(clearCtx_);
        }
        setStatusToast("BUFFER & LOG CLEARED", 1200);
        return;
    }
    if (ev.action == NavAction::TriggerLog) {
        if (logCb_) {
            logCb_(logCtx_);
        } else {
            setStatusToast("LOG READY (PHASE 4)", 1500);
        }
        return;
    }

    // Dispatch to active view
    switch (activeTab_) {
        case UiTab::Run:        handleRunInput(ev); break;
        case UiTab::Memories:   handleMemoriesInput(ev); break;
        case UiTab::KeyerSetup: handleKeyerSetupInput(ev); break;
        case UiTab::LogBuffer:  handleLogBufferInput(ev); break;
        case UiTab::Gps:        handleGpsInput(ev); break;
        case UiTab::Practice:   handlePracticeInput(ev); break;
        case UiTab::Koch:       handleKochInput(ev); break;
        default: break;
    }
}

void DisplayUI::handleRunInput(const InputEvent& ev) {
    if (ev.action == NavAction::ToggleRunInput) {
        uint8_t next = (static_cast<uint8_t>(runInputMode_) + 1) % 3;
        runInputMode_ = static_cast<RunInputMode>(next);
        if (runInputMode_ != RunInputMode::Alpha) {
            keyer_.clearTxQueue();
            memories_.stopBeacon();
        }
        if (runInputMode_ == RunInputMode::Paddle) {
            setStatusToast("RUN: PADDLE (F:. J:-)", 1500);
        } else if (runInputMode_ == RunInputMode::StraightKey) {
            setStatusToast("RUN: KEY (SPACE)", 1500);
        } else {
            setStatusToast("RUN: ALPHA KEYBOARD", 1200);
        }
        return;
    }

    if (ev.action == NavAction::CharTyped && ev.ch >= 32 && ev.ch <= 126) {
        if (runInputMode_ == RunInputMode::Alpha) {
            memories_.stopBeacon();
            keyer_.enqueueChar(ev.ch);
        }
    } else if (ev.action == NavAction::Select) {
        if (runInputMode_ == RunInputMode::Alpha && keyer_.isSendingAutoText()) {
            keyer_.enqueueChar(' ');
        }
        appendTxChar('\n');
    } else if (ev.action == NavAction::Back) {
        keyer_.clearTxQueue();
        setStatusToast("TX QUEUE CLEARED", 1000);
    }
}

void DisplayUI::handleMemoriesInput(const InputEvent& ev) {
    // 1. Keyboard text editor modal
    if (memEditActive_) {
        if (ev.action == NavAction::Select) {
            memories_.setSlot(memEditIndex_, memEditBuf_);
            memEditActive_ = false;
            notifyMemoriesChanged();
            setStatusToast("MEMORY SAVED", 1200);
        } else if (ev.action == NavAction::StopTx) {
            memEditActive_ = false;
            setStatusToast("EDIT CANCELLED", 1000);
        } else if (ev.action == NavAction::Back) {
            if (memEditLen_ > 0) {
                memEditBuf_[--memEditLen_] = '\0';
            }
        } else if (ev.action == NavAction::CharTyped && ev.ch >= 32 && ev.ch <= 126) {
            if (memEditLen_ + 1 < MemoryBank::kMaxSlotLen) {
                memEditBuf_[memEditLen_++] = static_cast<char>(toupper(static_cast<unsigned char>(ev.ch)));
                memEditBuf_[memEditLen_]   = '\0';
            }
        }
        return;
    }

    // 2. Paddle / Straight-Key recorder modal
    if (memories_.isRecordingPaddle()) {
        if (ev.action == NavAction::Select) {
            memories_.finishPaddleRecord();
            notifyMemoriesChanged();
            setStatusToast("PADDLE MEM SAVED", 1200);
        } else if (ev.action == NavAction::StopTx || ev.action == NavAction::Back) {
            memories_.cancelPaddleRecord();
            setStatusToast("RECORD CANCELLED", 1000);
        }
        return;
    }

    // 3. Normal 4x14 Memory Bank Browser
    uint8_t idx = MemoryBank::toIndex(memChapter_, memSlot_);

    if (ev.action == NavAction::Up) {
        memSlot_ = (memSlot_ == 0) ? (kMemorySlotsPerChapter - 1) : (memSlot_ - 1);
    } else if (ev.action == NavAction::Down) {
        memSlot_ = (memSlot_ + 1) % kMemorySlotsPerChapter;
    } else if (ev.action == NavAction::Left) {
        memChapter_ = (memChapter_ == 0) ? (kMemoryChapters - 1) : (memChapter_ - 1);
        notifyStationConfigChanged();
    } else if (ev.action == NavAction::Right) {
        memChapter_ = (memChapter_ + 1) % kMemoryChapters;
        notifyStationConfigChanged();
    } else if (ev.action == NavAction::Select) {
        if (memories_.playSlot(idx, keyer_)) {
            setStatusToast("SENDING MEMORY...", 1000);
            setActiveTab(UiTab::Run);
            notifyActiveTabChanged();
        } else {
            setStatusToast("SLOT EMPTY", 1000);
        }
    } else if (ev.action == NavAction::CharTyped) {
        char cmd = static_cast<char>(toupper(static_cast<unsigned char>(ev.ch)));
        if (cmd == 'E') {
            memories_.stopBeacon();
            memEditActive_ = true;
            memEditIndex_  = idx;
            snprintf(memEditBuf_, sizeof(memEditBuf_), "%s", memories_.getSlot(idx));
            memEditLen_ = strlen(memEditBuf_);
        } else if (cmd == 'R') {
            memories_.stopBeacon();
            keyer_.clearTxQueue();
            memories_.startPaddleRecord(idx);
        } else if (cmd == 'B') {
            if (memories_.beacon().enabled && memories_.beacon().slotIndex == idx) {
                memories_.stopBeacon();
                setStatusToast("BEACON OFF", 1200);
            } else {
                memories_.startBeacon(idx, sys_.millisNow());
                notifyMemoriesChanged();
                setStatusToast("BEACON STARTED", 1200);
            }
        } else if (cmd == 'C') {
            memories_.clearSlot(idx);
            notifyMemoriesChanged();
            setStatusToast("SLOT CLEARED", 1000);
        }
    }
}

void DisplayUI::handleKeyerSetupInput(const InputEvent& ev) {
    if (callEditActive_) {
        if (ev.action == NavAction::Select) {
            if (callEditLen_ > 0) {
                memories_.setStationCallsign(callEditBuf_);
                callEditActive_ = false;
                notifyStationConfigChanged();
                setStatusToast("CALLSIGN SAVED", 1200);
            } else {
                setStatusToast("CALLSIGN CANNOT BE EMPTY", 1200);
            }
        } else if (ev.action == NavAction::StopTx) {
            callEditActive_ = false;
            setStatusToast("EDIT CANCELLED", 1000);
        } else if (ev.action == NavAction::Back) {
            if (callEditLen_ > 0) {
                callEditBuf_[--callEditLen_] = '\0';
            }
        } else if (ev.action == NavAction::CharTyped) {
            char c = ev.ch;
            if (isalnum(static_cast<unsigned char>(c)) || c == '/' || c == '-') {
                if (callEditLen_ + 1 < sizeof(callEditBuf_)) {
                    callEditBuf_[callEditLen_++] = static_cast<char>(toupper(static_cast<unsigned char>(c)));
                    callEditBuf_[callEditLen_]   = '\0';
                }
            }
        }
        return;
    }

    if (ev.action == NavAction::Up) {
        menuCursor_ = (menuCursor_ == 0) ? (kSettingCount - 1) : (menuCursor_ - 1);
    } else if (ev.action == NavAction::Down) {
        menuCursor_ = (menuCursor_ + 1) % kSettingCount;
    } else if (menuCursor_ == 0 && (ev.action == NavAction::Select || ev.action == NavAction::Right)) {
        memories_.stopBeacon();
        callEditActive_ = true;
        snprintf(callEditBuf_, sizeof(callEditBuf_), "%s", memories_.stationCallsign());
        callEditLen_ = strlen(callEditBuf_);
    } else if (ev.action == NavAction::Left) {
        adjustSetting(-1);
    } else if (ev.action == NavAction::Right || ev.action == NavAction::Select) {
        adjustSetting(+1);
    }
}

void DisplayUI::handleLogBufferInput(const InputEvent& ev) {
    if (ev.action == NavAction::Select) {
        if (logCb_) {
            logCb_(logCtx_);
        } else {
            setStatusToast("SD LOGGER: PHASE 4", 1500);
        }
    } else if (ev.action == NavAction::CharTyped && (ev.ch == 'c' || ev.ch == 'C')) {
        clearCwScreen();
        if (clearCb_) clearCb_(clearCtx_);
        setStatusToast("BUFFER & LOG CLEARED", 1200);
    }
}

void DisplayUI::handleGpsInput(const InputEvent& ev) {
    if (qthEditActive_) {
        if (ev.action == NavAction::Select) {
            if (qthEditLen_ >= 4) {
                qthEditActive_ = false;
                if (gpsOverrideCb_) {
                    uint8_t newLen = (qthEditLen_ == 4) ? 4 : gpsStatus_.gridLength;
                    gpsOverrideCb_(true, qthEditBuf_, newLen, gpsOverrideCtx_);
                }
                setStatusToast("QTH OVERRIDE SAVED", 1200);
            } else {
                setStatusToast("ENTER 4 OR 6 CHARS", 1200);
            }
        } else if (ev.action == NavAction::StopTx) {
            qthEditActive_ = false;
            setStatusToast("EDIT CANCELLED", 1000);
        } else if (ev.action == NavAction::Back) {
            if (qthEditLen_ > 0) {
                qthEditBuf_[--qthEditLen_] = '\0';
            }
        } else if (ev.action == NavAction::CharTyped && isalnum(static_cast<unsigned char>(ev.ch))) {
            if (qthEditLen_ < 6) {
                char c = ev.ch;
                if (qthEditLen_ < 2) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
                else if (qthEditLen_ >= 4) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                qthEditBuf_[qthEditLen_++] = c;
                qthEditBuf_[qthEditLen_]   = '\0';
            }
        }
        return;
    }

    if (ev.action == NavAction::Select ||
        (ev.action == NavAction::CharTyped && (ev.ch == 'o' || ev.ch == 'O'))) {
        bool nextOvr = !gpsStatus_.overrideActive;
        if (gpsOverrideCb_) {
            gpsOverrideCb_(nextOvr, gpsStatus_.hasGrid ? gpsStatus_.grid : nullptr,
                           gpsStatus_.gridLength, gpsOverrideCtx_);
        }
        setStatusToast(nextOvr ? "GPS/LORA SLEEP (OVR)" : "GPS AUTO MODE", 1400);
    } else if (ev.action == NavAction::Left || ev.action == NavAction::Right ||
               (ev.action == NavAction::CharTyped && (ev.ch == 'l' || ev.ch == 'L'))) {
        uint8_t nextLen = (gpsStatus_.gridLength == 4) ? 6 : 4;
        if (gpsOverrideCb_) {
            gpsOverrideCb_(gpsStatus_.overrideActive,
                           gpsStatus_.hasGrid ? gpsStatus_.grid : nullptr,
                           nextLen, gpsOverrideCtx_);
        }
        setStatusToast(nextLen == 4 ? "QTH FORMAT: 4-CHAR" : "QTH FORMAT: 6-CHAR", 1200);
    } else if (ev.action == NavAction::CharTyped && (ev.ch == 'e' || ev.ch == 'E')) {
        qthEditActive_ = true;
        if (gpsStatus_.hasGrid) {
            snprintf(qthEditBuf_, sizeof(qthEditBuf_), "%s", gpsStatus_.grid);
            qthEditLen_ = strlen(qthEditBuf_);
        } else {
            qthEditBuf_[0] = '\0';
            qthEditLen_ = 0;
        }
    }
}

void DisplayUI::handlePracticeInput(const InputEvent& ev) {
    if (ev.action == NavAction::Right) {
        practice_.nextWord(keyer_);
    } else if (ev.action == NavAction::Left) {
        practice_.prevWord(keyer_);
    } else if (ev.action == NavAction::Select) {
        practice_.playCurrent(keyer_);
    } else if (ev.action == NavAction::Up) {
        practice_.setWpm(practice_.wpm() + 1, keyer_);
    } else if (ev.action == NavAction::Down) {
        if (practice_.wpm() > kMinWpm) practice_.setWpm(practice_.wpm() - 1, keyer_);
    } else if (ev.action == NavAction::CharTyped) {
        char cmd = static_cast<char>(toupper(static_cast<unsigned char>(ev.ch)));
        if (cmd == ' ' || cmd == 'A') {
            practice_.toggleAutoPlay(keyer_);
            setStatusToast(practice_.isAutoPlaying() ? "AUTO-PLAY ON" : "AUTO-PLAY PAUSED", 1000);
        } else if (cmd == 'N') {
            practice_.nextWord(keyer_);
        } else if (cmd == 'P') {
            practice_.prevWord(keyer_);
        } else if (cmd == 'R') {
            practice_.playCurrent(keyer_);
        } else if (cmd == 'H') {
            practice_.setRevealWord(!practice_.revealWord());
        } else if (cmd == 'F') {
            practice_.setFarnsworth(!practice_.farnsworth(), keyer_);
            setStatusToast(practice_.farnsworth() ? "FARNSWORTH: ON" : "FARNSWORTH: OFF", 1100);
        } else if (cmd == 'M') {
            practice_.cycleMode(keyer_);
            char msg[28];
            snprintf(msg, sizeof(msg), "PRACTICE: %s", practiceModeName(practice_.mode()));
            setStatusToast(msg, 1100);
        } else if (cmd == 'S') {
            practice_.shuffle(sys_.microsNow() ^ (sys_.millisNow() * 2654435761UL));
            practice_.playCurrent(keyer_);
            setStatusToast(practice_.mode() == PracticeMode::Words ? "500 WORDS SHUFFLED" : "NEW QSO GENERATED", 1100);
        }
    }
}

void DisplayUI::handleKochInput(const InputEvent& ev) {
    if (ev.action == NavAction::Select) {
        if (!koch_.isRunning()) {
            koch_.start(sys_.millisNow(), keyer_);
        } else if (koch_.canUnlockNext()) {
            if (koch_.unlockNextStage(sys_.millisNow(), keyer_)) {
                notifyKochChanged();
                char msg[32];
                snprintf(msg, sizeof(msg), "UNLOCKED STAGE %u/40!",
                         static_cast<unsigned>(koch_.stage()));
                setStatusToast(msg, 1400);
            }
        } else {
            koch_.stop(sys_.millisNow(), keyer_);
            notifyKochChanged();
        }
    } else if (ev.action == NavAction::Back) {
        koch_.toggleFocusTwoNew(keyer_);
        notifyKochChanged();
        setStatusToast(koch_.focusTwoNew() ? "DRILL: 2 NEWEST ONLY" : "DRILL: ALL UNLOCKED", 1200);
    } else if (ev.action == NavAction::Up) {
        koch_.setWpm(koch_.wpm() + 1, keyer_);
        notifyKochChanged();
    } else if (ev.action == NavAction::Down) {
        if (koch_.wpm() > kMinWpm) {
            koch_.setWpm(koch_.wpm() - 1, keyer_);
            notifyKochChanged();
        }
    } else if (ev.action == NavAction::Left) {
        if (koch_.stage() > KochTrainer::kMinStage) {
            koch_.setStage(koch_.stage() - 1, keyer_);
            notifyKochChanged();
        }
    } else if (ev.action == NavAction::Right) {
        if (koch_.stage() < KochTrainer::kMaxStage) {
            koch_.setStage(koch_.stage() + 1, keyer_);
            notifyKochChanged();
        }
    } else if (ev.action == NavAction::KochOrderToggle) {
        koch_.toggleOrder(sys_.millisNow(), keyer_);
        notifyKochChanged();
        char msg[28];
        snprintf(msg, sizeof(msg), "KOCH ORDER: %s", kochOrderName(koch_.order()));
        setStatusToast(msg, 1200);
    } else if (ev.action == NavAction::KochTrioToggle) {
        koch_.toggleTrioMode(keyer_);
        notifyKochChanged();
        setStatusToast(koch_.trioMode() ? "KOCH MODE: TRIO (3-CH)" : "KOCH MODE: SINGLE", 1200);
    } else if (ev.action == NavAction::KochReset) {
        koch_.resetStats(keyer_);
        notifyKochChanged();
        setStatusToast("KOCH STATS RESET", 1200);
    } else if (ev.action == NavAction::CharTyped) {
        if (ev.ch == ' ') {
            if (!koch_.isRunning()) {
                koch_.start(sys_.millisNow(), keyer_);
            } else {
                koch_.playCurrent(keyer_);
            }
        } else if (koch_.isRunning() &&
                   (isalnum(static_cast<unsigned char>(ev.ch)) ||
                    ev.ch == '.' || ev.ch == ',' || ev.ch == '/' ||
                    ev.ch == '?' || ev.ch == '=')) {
            if (koch_.isInActiveSet(ev.ch)) {
                koch_.submitGuess(ev.ch, sys_.millisNow(), keyer_);
                notifyKochChanged();
            }
        }
    }
}

void DisplayUI::adjustSetting(int delta) {
    KeyerSettings ks = keyer_.settings();
    bool memChanged = false;

    switch (menuCursor_) {
        case 0:  // Callsign (edited via Enter/Right modal)
            return;
        case 1: {  // Keyer Mode
            int m = (static_cast<int>(ks.mode) + delta + 5) % 5;
            ks.mode = static_cast<KeyerMode>(m);
            break;
        }
        case 2: {  // WPM
            int w = static_cast<int>(ks.wpm) + delta;
            if (w < kMinWpm) w = kMinWpm;
            if (w > kMaxWpm) w = kMaxWpm;
            ks.wpm = static_cast<uint8_t>(w);
            break;
        }
        case 3: {  // Weight %
            int wt = static_cast<int>(ks.weightPct) + delta * 2;
            if (wt < kMinWeightPct) wt = kMinWeightPct;
            if (wt > kMaxWeightPct) wt = kMaxWeightPct;
            ks.weightPct = static_cast<uint8_t>(wt);
            break;
        }
        case 4: {  // Paddles: Normal -> Swapped -> Off
            int state = !ks.paddlesEnabled ? 2 : (ks.paddleSwap ? 1 : 0);
            state = (state + delta + 3) % 3;
            ks.paddlesEnabled = (state != 2);
            ks.paddleSwap     = (state == 1);
            break;
        }
        case 5: {  // Sidetone Hz
            int hz = static_cast<int>(ks.sidetoneHz) + delta * 25;
            if (hz < kMinSidetoneHz) hz = kMinSidetoneHz;
            if (hz > kMaxSidetoneHz) hz = kMaxSidetoneHz;
            ks.sidetoneHz = static_cast<uint16_t>(hz);
            break;
        }
        case 6:  // Sidetone Mute
            ks.sidetoneMute = !ks.sidetoneMute;
            break;
        case 7:  // Rig Key Output Enable
            ks.keyRigEnabled = !ks.keyRigEnabled;
            break;
        case 8:  // Mic Listening Enable
            decoderSettings_.enabled = !decoderSettings_.enabled;
            break;
        case 9: {  // RX Squelch (1..9)
            int sq = static_cast<int>(decoderSettings_.squelch) + delta;
            if (sq < 1) sq = 1;
            if (sq > 9) sq = 9;
            decoderSettings_.squelch = static_cast<uint8_t>(sq);
            break;
        }
        case 10: {  // Decoder Target Pitch Hz
            int hz = static_cast<int>(decoderSettings_.targetPitchHz) + delta * 25;
            if (hz < 300) hz = 300;
            if (hz > 1200) hz = 1200;
            decoderSettings_.targetPitchHz = static_cast<uint16_t>(hz);
            break;
        }
        case 11:  // Decoder Auto-Pitch
            decoderSettings_.autoPitch = !decoderSettings_.autoPitch;
            break;
        case 12: {  // Beacon Interval (sec)
            int iv = static_cast<int>(memories_.beacon().intervalSec) + delta * 5;
            if (iv < 5) iv = 5;
            if (iv > 600) iv = 600;
            memories_.beacon().intervalSec = static_cast<uint16_t>(iv);
            memChanged = true;
            break;
        }
        case 13:  // Beacon Auto-Start on Boot
            memories_.beacon().autoStart = !memories_.beacon().autoStart;
            memChanged = true;
            break;
        default:
            break;
    }

    keyer_.setSettings(ks);
    notifySettingsChanged();
    if (memChanged) {
        notifyMemoriesChanged();
    }
}

void DisplayUI::drawStatusBar() {
    const int16_t w = display_.width();
    display_.fillRect(0, 0, w, 16, kColBarBg);
    display_.drawFastHLine(0, 16, w, kColBorder);

    const KeyerSettings& ks = keyer_.settings();
    bool tx = keyer_.isTransmitting(sys_.microsNow());

    char leftBuf[32];
    snprintf(leftBuf, sizeof(leftBuf), "%s %2uw %uHz",
             keyerModeShortName(ks.mode), ks.wpm, ks.sidetoneHz);
    display_.drawText(3, 4, leftBuf, kColText, kColBarBg, 1);

    // Status pill: red TX only when rig key is actually enabled; cyan PR for practice/sidetone-only
    uint16_t stateBg = kColBorder;
    uint16_t badgeFg = kColText;
    const char* badge = "--";
    if (practice_.isActive() || koch_.isActive()) {
        stateBg = tx ? kColTabActive : kColBorder;
        badge   = "PR";
    } else if (tx) {
        stateBg = ks.keyRigEnabled ? kColAlertRed : kColTabActive;
        badge   = ks.keyRigEnabled ? "TX" : "PR";
    } else if (memories_.beacon().enabled) {
        stateBg = kColTxAmber;
        badgeFg = 0x0000;
        badge   = "BN";
    } else if (decoderSettings_.enabled) {
        stateBg = 0x0320;
        badge   = "RX";
    }
    display_.fillRect(114, 2, 22, 12, stateBg);
    display_.drawText(117, 4, badge, badgeFg, stateBg, 1);

    // Ring Buffer elapsed time & battery
    char mmss[8];
    formatMMSS(ringStatus_.bufferedSec, mmss, sizeof(mmss));
    char rightBuf[24];
    snprintf(rightBuf, sizeof(rightBuf), "%s%s %u%%",
             ringStatus_.active ? "*" : " ",
             mmss,
             sys_.batteryPercent());
    display_.drawText(142, 4, rightBuf, ringStatus_.active ? kColRxGreen : kColDim, kColBarBg, 1);
}

void DisplayUI::drawFunctionBar() {
    const int16_t w = display_.width();
    const int16_t h = display_.height();
    const int16_t barY = h - 16;
    display_.fillRect(0, barY, w, 16, kColBarBg);
    display_.drawFastHLine(0, barY, w, kColBorder);

    static const char* kTabNames[static_cast<uint8_t>(UiTab::Count)] = {
        "RUN", "MEM", "KEY", "LOG", "GPS", "PRC", "KCH"
    };

    UiTab visible[static_cast<uint8_t>(UiTab::Count)];
    uint8_t visCount = 0;
    for (uint8_t i = 0; i < static_cast<uint8_t>(UiTab::Count); ++i) {
        UiTab t = static_cast<UiTab>(i);
        if (!gpsAvailable_ && t == UiTab::Gps) continue;
        visible[visCount++] = t;
    }

    const int16_t tabW = w / static_cast<int16_t>(visCount);
    const int16_t startX = (w - tabW * static_cast<int16_t>(visCount)) / 2;

    for (uint8_t i = 0; i < visCount; ++i) {
        UiTab t = visible[i];
        int16_t x = startX + i * tabW;
        bool active = (activeTab_ == t);
        uint16_t bg = active ? kColTabActive : kColBarBg;
        uint16_t fg = active ? kColText : kColDim;
        display_.fillRect(x + 1, barY + 2, tabW - 2, 13, bg);
        int16_t textX = x + (tabW - 18) / 2;
        display_.drawText(textX, barY + 5, kTabNames[static_cast<uint8_t>(t)], fg, bg, 1);
    }
}

void DisplayUI::drawRunView() {
    const int16_t w = display_.width();

    // 1. Scrolling Decoded RX / Sent TX CW Area (y = 18..86)
    display_.fillRect(2, 18, w - 4, 68, kColPanelBg);
    display_.drawRect(2, 18, w - 4, 68, kColBorder);

    if (lineCount_ == 0) {
        display_.drawText(6, 24, "Ready. Type CW or use paddles.", kColDim, kColPanelBg, 1);
        display_.drawText(6, 38, "Tab:Views Fn+M:Mic Fn+L:Log", kColDim, kColPanelBg, 1);
        display_.drawText(6, 52, "Fn+K:Mode  Fn+A:Bank  Fn+1..0:Mem", kColDim, kColPanelBg, 1);
    } else {
        for (size_t i = 0; i < lineCount_; ++i) {
            int16_t y = 22 + static_cast<int16_t>(i) * 12;
            uint16_t col = lines_[i].isTx ? kColTxAmber : kColRxGreen;
            display_.drawText(6, y, lines_[i].text, col, kColPanelBg, 1);
        }
    }

    // 2. Live Mic VU + Goertzel Tone Meter + QTH Strip (y = 89..116)
    char sigLabel[24];
    snprintf(sigLabel, sizeof(sigLabel), "%s %3uHz %2uw",
             decoderStatus_.micRunning ? "MIC" : "OFF",
             decoderStatus_.detectedHz, decoderStatus_.estimatedWpm);
    display_.drawText(4, 90, sigLabel,
                      decoderStatus_.micRunning ? kColRxGreen : kColDim, kColBg, 1);

    // Compact VU / Goertzel bar (cleared when mic is off)
    display_.drawRect(96, 90, 50, 8, kColBorder);
    if (decoderStatus_.micRunning) {
        int16_t levelPct = decoderStatus_.toneDetected ? decoderStatus_.signalLevel : decoderStatus_.micLevel;
        int16_t sigFill = (levelPct * 48) / 100;
        if (sigFill > 48) sigFill = 48;
        if (sigFill > 0) {
            display_.fillRect(97, 91, sigFill, 6,
                              decoderStatus_.toneDetected ? kColRxGreen : kColTxAmber);
        }
    }

    // Prominent QTH Grid Square right on the RUN page (cyan = live lock, amber = last known/override)
    char qBuf[20];
    if (gpsStatus_.hasGrid) {
        char fmtGrid[7];
        gpsStatus_.formatGrid(fmtGrid);
        snprintf(qBuf, sizeof(qBuf), "QTH:%s", fmtGrid);
        display_.drawText(152, 90, qBuf,
                          gpsStatus_.hasFix ? kColAccentCyan : kColTxAmber, kColBg, 1);
    } else if (gpsAvailable_) {
        snprintf(qBuf, sizeof(qBuf), "QTH:--- %us", static_cast<unsigned>(gpsStatus_.satellites));
        display_.drawText(152, 90, qBuf, kColDim, kColBg, 1);
    } else {
        display_.drawText(152, 90, "QTH: --", kColDim, kColBg, 1);
    }

    char curStr[8], maxStr[8], bufInfo[24];
    formatMMSS(ringStatus_.bufferedSec, curStr, sizeof(curStr));
    formatMMSS(ringStatus_.maxSec, maxStr, sizeof(maxStr));
    snprintf(bufInfo, sizeof(bufInfo), "BUF %s/%s", curStr, maxStr);
    display_.drawText(4, 104, bufInfo, kColAccentCyan, kColBg, 1);

    display_.drawRect(96, 104, 22, 8, kColBorder);
    int16_t bufFill = 0;
    if (ringStatus_.maxSec > 0) {
        bufFill = static_cast<int16_t>((ringStatus_.bufferedSec * 20UL) / ringStatus_.maxSec);
        if (bufFill > 20) bufFill = 20;
    }
    if (bufFill > 0) {
        display_.fillRect(97, 105, bufFill, 6, kColAccentCyan);
    }

    // Active Activity Bank badge (COMMON/POTA/SOTA/FD/...) cycled via Fn+A
    const char* bankName = activityBankName(memChapter_);
    int16_t bankW = static_cast<int16_t>(strlen(bankName)) * 6;
    int16_t bankX = 120 + (40 - bankW) / 2;
    display_.fillRect(120, 102, 40, 12, kColPanelBg);
    display_.drawRect(120, 102, 40, 12, kColAccentCyan);
    display_.drawText(bankX, 104, bankName, kColAccentCyan, kColPanelBg, 1);

    // RUN keyboard input mode badge (ALPHA / PAD / KEY) toggled via Fn+K
    uint16_t modeBg  = kColPanelBg;
    uint16_t modeBdr = kColBorder;
    uint16_t modeFg  = kColDim;
    const char* modeTxt = "ALPHA Fn+K";
    int16_t txtX = 170;
    if (runInputMode_ == RunInputMode::Paddle) {
        modeBg  = kColTabActive;
        modeBdr = kColAccentCyan;
        modeFg  = kColText;
        modeTxt = "PAD F:. J:-";
        txtX    = 167;
    } else if (runInputMode_ == RunInputMode::StraightKey) {
        modeBg  = kColTxAmber;
        modeBdr = kColTxAmber;
        modeFg  = 0x0000;
        modeTxt = "KEY [SPACE]";
        txtX    = 167;
    }
    display_.fillRect(162, 102, 76, 12, modeBg);
    display_.drawRect(162, 102, 76, 12, modeBdr);
    display_.drawText(txtX, 104, modeTxt, modeFg, modeBg, 1);
}

void DisplayUI::drawMemoriesView() {
    const int16_t w = display_.width();

    // Modal 1: Keyboard Editor
    if (memEditActive_) {
        char hdr[40];
        snprintf(hdr, sizeof(hdr), "EDIT M%02u (Ent:Save `:Cancel)", static_cast<unsigned>(memEditIndex_ + 1));
        display_.drawText(4, 20, hdr, kColTxAmber, kColBg, 1);

        display_.fillRect(4, 34, w - 8, 66, kColPanelBg);
        display_.drawRect(4, 34, w - 8, 66, kColTxAmber);

        // Wrap up to 3 lines of 36 chars
        for (int line = 0; line < 3; ++line) {
            size_t off = static_cast<size_t>(line) * 36;
            if (off > memEditLen_) break;
            char seg[38];
            snprintf(seg, sizeof(seg), "%.36s%s", memEditBuf_ + off,
                     (off + 36 > memEditLen_) ? "_" : "");
            display_.drawText(8, 40 + line * 16, seg, kColText, kColPanelBg, 1);
        }
        display_.drawText(4, 105, "Macros:[CALL] [QTH] [TOD] [C1-0]", kColDim, kColBg, 1);
        return;
    }

    // Modal 2: Paddle / Straight-Key Recorder
    if (memories_.isRecordingPaddle()) {
        char hdr[40];
        snprintf(hdr, sizeof(hdr), "REC PADDLE -> M%02u", static_cast<unsigned>(memories_.recordingSlot() + 1));
        display_.drawText(4, 20, hdr, kColAlertRed, kColBg, 1);

        display_.fillRect(4, 34, w - 8, 56, kColPanelBg);
        display_.drawRect(4, 34, w - 8, 56, kColAlertRed);

        const char* prev = memories_.recordedPreview();
        display_.drawText(8, 42, (prev[0] != '\0') ? prev : "(Key Morse on paddle...)",
                          kColRxGreen, kColPanelBg, 1);
        display_.drawText(4, 96, "Enter: Save to SD   `: Cancel", kColDim, kColBg, 1);
        return;
    }

    // Normal 10-Bank (COMMON + 9 Activities) x 10-Slot Browser
    char hdr[42];
    if (memories_.beacon().enabled) {
        snprintf(hdr, sizeof(hdr), "MEM [%s] BCN:M%02u(%us)",
                 activityBankName(memChapter_),
                 static_cast<unsigned>(memories_.beacon().slotIndex + 1),
                 static_cast<unsigned>(memories_.beacon().intervalSec));
    } else {
        snprintf(hdr, sizeof(hdr), "MEM [%s] %u/10 (Lt/Rt:Bank)",
                 activityBankName(memChapter_),
                 static_cast<unsigned>(memChapter_ + 1));
    }
    display_.drawText(4, 19, hdr, kColAccentCyan, kColBg, 1);

    // 4-row scrolling window within current bank (0..9 -> Fn+1..9, 0)
    int startRow = (memSlot_ > 1) ? (memSlot_ - 1) : 0;
    if (startRow > kMemorySlotsPerChapter - 4) startRow = kMemorySlotsPerChapter - 4;

    for (int r = 0; r < 4; ++r) {
        uint8_t s = static_cast<uint8_t>(startRow + r);
        uint8_t idx = MemoryBank::toIndex(memChapter_, s);
        uint8_t fnKey = (s == 9) ? 0 : static_cast<uint8_t>(s + 1);
        int16_t y = 31 + r * 18;
        bool sel = (s == memSlot_);
        bool isBcn = (memories_.beacon().enabled && memories_.beacon().slotIndex == idx);

        uint16_t bg = sel ? kColTabActive : kColPanelBg;
        display_.fillRect(4, y, w - 8, 16, bg);
        display_.drawRect(4, y, w - 8, 16, sel ? kColAccentCyan : kColBorder);

        const char* txt = memories_.getSlot(idx);
        char row[42];
        snprintf(row, sizeof(row), "%s%u M%02u:%.27s",
                 isBcn ? "*" : " ",
                 static_cast<unsigned>(fnKey),
                 static_cast<unsigned>(idx + 1),
                 (txt[0] != '\0') ? txt : "(empty)");
        display_.drawText(6, y + 4, row, (txt[0] != '\0') ? kColText : kColDim, bg, 1);
    }

    display_.drawText(4, 106, "Ent:Tx E:Edit R:Rec B:Bcn C:Clr", kColDim, kColBg, 1);
}

void DisplayUI::drawKeyerSetupView() {
    const int16_t w = display_.width();
    const KeyerSettings& ks = keyer_.settings();

    if (callEditActive_) {
        display_.drawText(4, 20, "EDIT CALLSIGN (Ent:Save `:Cancel)", kColTxAmber, kColBg, 1);
        display_.fillRect(4, 38, w - 8, 42, kColPanelBg);
        display_.drawRect(4, 38, w - 8, 42, kColTxAmber);
        char buf[20];
        snprintf(buf, sizeof(buf), "%s_", callEditBuf_);
        display_.drawText(14, 51, buf, kColText, kColPanelBg, 2);
        display_.drawText(4, 92, "Used by [CALL] macro & ADIF logs", kColDim, kColBg, 1);
        return;
    }

    display_.drawText(4, 20, "KEYER & DECODER (Up/Dn, Lt/Rt)", kColAccentCyan, kColBg, 1);

    char valBuf[kSettingCount][20];
    snprintf(valBuf[0], 20, "%s [Ent]", memories_.stationCallsign());
    snprintf(valBuf[1], 20, "%s", keyerModeFullName(ks.mode));
    snprintf(valBuf[2], 20, "%u WPM", ks.wpm);
    snprintf(valBuf[3], 20, "%u %%", ks.weightPct);
    snprintf(valBuf[4], 20, "%s", !ks.paddlesEnabled ? "Off" : (ks.paddleSwap ? "Swapped" : "Normal"));
    snprintf(valBuf[5], 20, "%u Hz", ks.sidetoneHz);
    snprintf(valBuf[6], 20, "%s", ks.sidetoneMute ? "Muted" : "On");
    snprintf(valBuf[7], 20, "%s", ks.keyRigEnabled ? "Enabled" : "Practice");
    snprintf(valBuf[8], 20, "%s", decoderSettings_.enabled ? "On" : "Off");
    snprintf(valBuf[9], 20, "%u / 9", decoderSettings_.squelch);
    snprintf(valBuf[10], 20, "%u Hz", decoderSettings_.targetPitchHz);
    snprintf(valBuf[11], 20, "%s", decoderSettings_.autoPitch ? "Auto" : "Manual");
    snprintf(valBuf[12], 20, "%u sec", memories_.beacon().intervalSec);
    snprintf(valBuf[13], 20, "%s", memories_.beacon().autoStart ? "On" : "Off");

    static const char* kLabels[kSettingCount] = {
        "Callsign", "Mode", "Speed", "Weight", "Paddles", "Sidetone",
        "Audio", "Rig Key", "Mic RX", "RX Sq", "RX Pitch",
        "RX Track", "Bcn Intv", "Bcn Auto"
    };

    int startIdx = (menuCursor_ > 2) ? (menuCursor_ - 2) : 0;
    if (startIdx > kSettingCount - 5) startIdx = kSettingCount - 5;
    if (startIdx < 0) startIdx = 0;

    for (int row = 0; row < 5 && (startIdx + row) < kSettingCount; ++row) {
        int idx = startIdx + row;
        int16_t y = 33 + row * 17;
        bool sel = (idx == menuCursor_);
        uint16_t bg = sel ? kColTabActive : kColPanelBg;
        display_.fillRect(4, y, w - 8, 15, bg);
        display_.drawText(8, y + 4, kLabels[idx], sel ? kColText : kColDim, bg, 1);
        display_.drawText(110, y + 4, valBuf[idx], sel ? kColAccentCyan : kColText, bg, 1);
    }
}

void DisplayUI::drawLogBufferView() {
    display_.drawText(4, 20, "AUDIO RING BUFFER & QSO LOGGER", kColAccentCyan, kColBg, 1);

    char curStr[8], maxStr[8], line[42];
    formatMMSS(ringStatus_.bufferedSec, curStr, sizeof(curStr));
    formatMMSS(ringStatus_.maxSec, maxStr, sizeof(maxStr));

    snprintf(line, sizeof(line), "Backend : %s (%s)",
             ringStatus_.isPsram ? "PSRAM RAM" : "SD Segments",
             ringStatus_.active ? "RECORDING" : "STANDBY");
    display_.drawText(6, 36, line, kColText, kColBg, 1);

    snprintf(line, sizeof(line), "Buffered: %s / %s", curStr, maxStr);
    display_.drawText(6, 50, line, kColRxGreen, kColBg, 1);

    snprintf(line, sizeof(line), "Saved   : %lu QSOs (Free:%luMB)",
             static_cast<unsigned long>(ringStatus_.savedLogCount),
             static_cast<unsigned long>(ringStatus_.sdFreeMB));
    display_.drawText(6, 62, line, kColDim, kColBg, 1);

    if (gpsStatus_.hasFix) {
        snprintf(line, sizeof(line), "GPS QTH : %s (%usat) %.2s:%.2sZ",
                 gpsStatus_.grid,
                 static_cast<unsigned>(gpsStatus_.satellites),
                 gpsStatus_.utcTime[0] ? gpsStatus_.utcTime : "--",
                 gpsStatus_.utcTime[0] ? (gpsStatus_.utcTime + 2) : "--");
        display_.drawText(6, 74, line, kColAccentCyan, kColBg, 1);
    } else {
        snprintf(line, sizeof(line), "GPS QTH : Searching (%u sats)",
                 static_cast<unsigned>(gpsStatus_.satellites));
        display_.drawText(6, 74, line, kColDim, kColBg, 1);
    }

    display_.fillRect(10, 88, 126, 22, kColTabActive);
    display_.drawRect(10, 88, 126, 22, kColAccentCyan);
    display_.drawText(16, 95, "[ENT] SAVE QSO LOG", kColText, kColTabActive, 1);

    display_.fillRect(144, 88, 86, 22, kColPanelBg);
    display_.drawRect(144, 88, 86, 22, kColTxAmber);
    display_.drawText(152, 95, "[C] CLEAR", kColTxAmber, kColPanelBg, 1);
}

void DisplayUI::drawGpsView() {
    if (qthEditActive_) {
        display_.drawText(4, 20, "SET MANUAL QTH GRID (4-6 chars)", kColTxAmber, kColBg, 1);
        display_.fillRect(20, 38, 200, 36, kColPanelBg);
        display_.drawRect(20, 38, 200, 36, kColTxAmber);
        char show[10];
        snprintf(show, sizeof(show), "%s_", qthEditBuf_);
        display_.drawText(54, 48, show, kColAccentCyan, kColPanelBg, 2);
        display_.drawText(4, 84, "Example: CM87ss   Del:Back", kColDim, kColBg, 1);
        display_.drawText(4, 98, "Enter: Save & Sleep LoRa/GPS", kColRxGreen, kColBg, 1);
        return;
    }

    display_.drawText(4, 19, "GPS & MAIDENHEAD QTH", kColAccentCyan, kColBg, 1);

    // Large 2x QTH Grid box on the left, Fix/Sats/NMEA on the right
    display_.fillRect(4, 31, 96, 32, kColPanelBg);
    display_.drawRect(4, 31, 96, 32,
                      gpsStatus_.hasFix ? kColRxGreen : (gpsStatus_.hasGrid ? kColTxAmber : kColBorder));
    char dispGrid[7];
    if (gpsStatus_.hasGrid) {
        gpsStatus_.formatGrid(dispGrid);
    } else {
        snprintf(dispGrid, sizeof(dispGrid), "%s", (gpsStatus_.gridLength == 4) ? "----" : "------");
    }
    display_.drawText(14, 40, dispGrid,
                      gpsStatus_.hasFix ? kColAccentCyan : (gpsStatus_.hasGrid ? kColTxAmber : kColDim),
                      kColPanelBg, 2);

    char line[44];
    const char* fixTxt = gpsStatus_.overrideActive ? "OVR(LP)"
                                                   : (gpsStatus_.hasFix ? "LOCKED"
                                                                        : (gpsStatus_.hasGrid ? "LAST" : "SEARCH"));
    uint16_t fixCol    = gpsStatus_.hasFix ? kColRxGreen : kColTxAmber;
    snprintf(line, sizeof(line), "%s  [%uch]", fixTxt, static_cast<unsigned>(gpsStatus_.gridLength));
    display_.drawText(106, 32, line, fixCol, kColBg, 1);

    if (gpsStatus_.overrideActive) {
        display_.drawText(106, 44, "LORA: SLEEP", kColDim, kColBg, 1);
        display_.drawText(106, 56, "GPS : STANDBY", kColDim, kColBg, 1);
        display_.drawText(4, 70, "Manual QTH active (saves power).", kColText, kColBg, 1);
        display_.drawText(4, 82, "Used in [QTH] macro & ADIF logs.", kColDim, kColBg, 1);
    } else {
        snprintf(line, sizeof(line), "SATS: %u  HDOP:%.1f",
                 static_cast<unsigned>(gpsStatus_.satellites),
                 static_cast<double>(gpsStatus_.hdop));
        display_.drawText(106, 44, line, kColText, kColBg, 1);

        snprintf(line, sizeof(line), "NMEA: %lu rx",
                 static_cast<unsigned long>(gpsStatus_.sentencesRx));
        display_.drawText(106, 56, line, gpsStatus_.sentencesRx > 0 ? kColDim : kColAlertRed, kColBg, 1);

        if (gpsStatus_.hasFix) {
            double latAbs = (gpsStatus_.latitude < 0) ? -gpsStatus_.latitude : gpsStatus_.latitude;
            double lonAbs = (gpsStatus_.longitude < 0) ? -gpsStatus_.longitude : gpsStatus_.longitude;
            snprintf(line, sizeof(line), "LAT %.5f%c  LON %.5f%c",
                     latAbs, (gpsStatus_.latitude >= 0) ? 'N' : 'S',
                     lonAbs, (gpsStatus_.longitude >= 0) ? 'E' : 'W');
            display_.drawText(4, 70, line, kColText, kColBg, 1);

            snprintf(line, sizeof(line), "ALT:%.0fm UTC %.2s:%.2s:%.2sZ [%s]",
                     static_cast<double>(gpsStatus_.altitudeM),
                     gpsStatus_.hasTime ? gpsStatus_.utcTime : "--",
                     gpsStatus_.hasTime ? (gpsStatus_.utcTime + 2) : "--",
                     gpsStatus_.hasTime ? (gpsStatus_.utcTime + 4) : "--",
                     memories_.greeting());
            display_.drawText(4, 82, line, kColRxGreen, kColBg, 1);
        } else {
            display_.drawText(4, 70, "Waiting for 4+ satellites...", kColDim, kColBg, 1);
            display_.drawText(4, 82, "Place Cap GPS facing open sky.", kColDim, kColBg, 1);
        }
    }

    display_.drawText(4, 102, "Ent:Auto/Ovr E:Edit L:4/6ch", kColAccentCyan, kColBg, 1);
}

void DisplayUI::drawPracticeView() {
    const int16_t w = display_.width();

    char hdr[44];
    const char* mName = practiceModeName(practice_.mode());
    if (practice_.mode() == PracticeMode::Words) {
        if (practice_.farnsworth()) {
            snprintf(hdr, sizeof(hdr), "%s #%03u/500 %2u/%2uwF",
                     mName,
                     static_cast<unsigned>(practice_.currentPosition() + 1),
                     static_cast<unsigned>(practice_.effectiveCharWpm()),
                     static_cast<unsigned>(practice_.wpm()));
        } else {
            snprintf(hdr, sizeof(hdr), "%s #%03u/500  %2u WPM",
                     mName,
                     static_cast<unsigned>(practice_.currentPosition() + 1),
                     static_cast<unsigned>(practice_.wpm()));
        }
    } else {
        if (practice_.farnsworth()) {
            snprintf(hdr, sizeof(hdr), "%s QSO #%03u  %2u/%2uwF",
                     mName,
                     static_cast<unsigned>(practice_.currentPosition() + 1),
                     static_cast<unsigned>(practice_.effectiveCharWpm()),
                     static_cast<unsigned>(practice_.wpm()));
        } else {
            snprintf(hdr, sizeof(hdr), "%s QSO #%03u   %2u WPM",
                     mName,
                     static_cast<unsigned>(practice_.currentPosition() + 1),
                     static_cast<unsigned>(practice_.wpm()));
        }
    }
    display_.drawText(4, 19, hdr, kColAccentCyan, kColBg, 1);

    // Status pills: AUTO/STEP, TEXT SHOW/HIDE, FARN ON/OFF
    uint16_t autoBg = practice_.isAutoPlaying() ? 0x0320 : kColPanelBg;
    display_.fillRect(4, 31, 74, 13, autoBg);
    display_.drawRect(4, 31, 74, 13, practice_.isAutoPlaying() ? kColRxGreen : kColBorder);
    display_.drawText(10, 34, practice_.isAutoPlaying() ? "AUTO:PLAY" : "AUTO:STEP",
                      practice_.isAutoPlaying() ? kColText : kColDim, autoBg, 1);

    display_.fillRect(83, 31, 74, 13, kColPanelBg);
    display_.drawRect(83, 31, 74, 13, kColBorder);
    display_.drawText(89, 34, practice_.revealWord() ? "TEXT:SHOW" : "TEXT:HIDE",
                      practice_.revealWord() ? kColText : kColTxAmber, kColPanelBg, 1);

    uint16_t farnBg = practice_.farnsworth() ? kColTabActive : kColPanelBg;
    display_.fillRect(162, 31, 74, 13, farnBg);
    display_.drawRect(162, 31, 74, 13, practice_.farnsworth() ? kColAccentCyan : kColBorder);
    display_.drawText(168, 34, practice_.farnsworth() ? "FARN: ON" : "FARN: OFF",
                      practice_.farnsworth() ? kColText : kColDim, farnBg, 1);

    // Current word or wrapped POTA/SOTA exchange box
    display_.fillRect(8, 48, w - 16, 36, kColPanelBg);
    display_.drawRect(8, 48, w - 16, 36, kColAccentCyan);

    const char* word = practice_.revealWord() ? practice_.currentWord() : "[ HIDDEN ]";
    size_t len = strlen(word);
    bool bigFont = (practice_.mode() == PracticeMode::Words ||
                    practice_.mode() == PracticeMode::Callsigns ||
                    !practice_.revealWord());
    if (bigFont) {
        int16_t textPx = static_cast<int16_t>(len * 12);
        int16_t tx = (w - textPx) / 2;
        if (tx < 12) tx = 12;
        display_.drawText(tx, 58, word,
                          practice_.revealWord() ? kColText : kColDim, kColPanelBg, 2);
    } else {
        // Wrap POTA/SOTA QSO exchange cleanly across up to 2 lines (34 chars/line)
        char line1[36] = {};
        char line2[36] = {};
        if (len <= 34) {
            snprintf(line1, sizeof(line1), "%s", word);
            display_.drawText(14, 62, line1, kColText, kColPanelBg, 1);
        } else {
            size_t split = 34;
            while (split > 16 && word[split] != ' ') split--;
            if (word[split] != ' ') split = 34;
            memcpy(line1, word, split);
            line1[split] = '\0';
            const char* rest = word + split;
            while (*rest == ' ') rest++;
            snprintf(line2, sizeof(line2), "%.34s", rest);
            display_.drawText(14, 54, line1, kColText, kColPanelBg, 1);
            display_.drawText(14, 68, line2, kColRxGreen, kColPanelBg, 1);
        }
    }

    // Previous item reference + Rig Safe reminder
    char prevLine[44];
    snprintf(prevLine, sizeof(prevLine), "Prev:%.18s  RIG:SAFE",
             practice_.revealWord() ? practice_.prevWordText() : "---");
    display_.drawText(4, 89, prevLine, kColDim, kColBg, 1);

    // Controls footer
    display_.drawText(4, 103, "M:Mode Lt/Rt:Nav Ent:Rep A:Aut F:Frn", kColTxAmber, kColBg, 1);
}

void DisplayUI::drawKochView() {
    const int16_t w = display_.width();
    uint32_t nowMs = sys_.millisNow();

    // Header: KOCH ARRL/LCWO/LICW, Stage/40, WPM, Session Timer
    char sessStr[8];
    formatMMSS(koch_.sessionSeconds(nowMs), sessStr, sizeof(sessStr));
    char hdr[42];
    snprintf(hdr, sizeof(hdr), "KOCH %-4s %2u/40  %2uw  %s",
             kochOrderName(koch_.order()),
             static_cast<unsigned>(koch_.stage()),
             static_cast<unsigned>(koch_.wpm()),
             sessStr);
    display_.drawText(4, 19, hdr, kColAccentCyan, kColBg, 1);

    // 3 Stat Cards: Accuracy %, Attempts, Mode / Unlock status (no target characters shown!)
    uint8_t acc = koch_.accuracyPct();
    uint16_t accCol = (koch_.attempts() == 0) ? kColDim
                                              : (acc >= 90 ? kColRxGreen : (acc >= 75 ? kColTxAmber : kColAlertRed));
    display_.fillRect(4, 31, 72, 14, kColPanelBg);
    display_.drawRect(4, 31, 72, 14, accCol);
    char accBuf[16];
    snprintf(accBuf, sizeof(accBuf), "ACC:%3u%%", static_cast<unsigned>(acc));
    display_.drawText(10, 34, accBuf, accCol, kColPanelBg, 1);

    display_.fillRect(80, 31, 76, 14, kColPanelBg);
    display_.drawRect(80, 31, 76, 14, kColBorder);
    char tryBuf[16];
    snprintf(tryBuf, sizeof(tryBuf), "TRY:%u/%u",
             static_cast<unsigned>(koch_.correct()),
             static_cast<unsigned>(koch_.attempts()));
    display_.drawText(85, 34, tryBuf, kColText, kColPanelBg, 1);

    bool ready = koch_.canUnlockNext();
    uint16_t modBg  = ready ? 0x0320 : (koch_.trioMode() ? kColTabActive : (koch_.focusTwoNew() ? kColTxAmber : kColPanelBg));
    uint16_t modBdr = ready ? kColRxGreen : (koch_.trioMode() ? kColAccentCyan : (koch_.focusTwoNew() ? kColTxAmber : kColBorder));
    uint16_t modFg  = (!ready && !koch_.trioMode() && koch_.focusTwoNew()) ? 0x0000 : kColText;
    const char* modTxt = ready ? "UNLOCK!"
                               : (koch_.trioMode() ? (koch_.focusTwoNew() ? "TRIO+2" : "TRIO")
                                                  : (koch_.focusTwoNew() ? "2-NEW" : "ALL SET"));
    display_.fillRect(160, 31, 76, 14, modBg);
    display_.drawRect(160, 31, 76, 14, modBdr);
    display_.drawText(168, 34, modTxt, modFg, modBg, 1);

    // Main Drill Status Panel (strictly stats & audio prompts — never reveals playing char!)
    uint16_t boxBdr = ready ? kColRxGreen
                            : (koch_.lastFeedback() == KochFeedback::Correct
                                   ? kColRxGreen
                                   : (koch_.lastFeedback() == KochFeedback::Wrong ? kColAlertRed : kColAccentCyan));
    display_.fillRect(8, 49, w - 16, 36, kColPanelBg);
    display_.drawRect(8, 49, w - 16, 36, boxBdr);

    if (!koch_.isRunning()) {
        display_.drawText(60, 55, "PAUSED / READY", kColAccentCyan, kColPanelBg, 1);
        display_.drawText(16, 70, "Enter or Space to start", kColText, kColPanelBg, 1);
    } else if (koch_.trioMode()) {
        // 3 centered boxes filled with grey '?' -> green or red as each character is entered
        const int16_t boxW = 54;
        const int16_t boxH = 26;
        const int16_t gap  = 12;
        const int16_t startX = (w - (boxW * 3 + gap * 2)) / 2;
        const int16_t boxY = 54;
        for (uint8_t i = 0; i < KochTrainer::kTrioLen; ++i) {
            int16_t bx = startX + i * (boxW + gap);
            KochFeedback res = koch_.groupResult(i);
            uint16_t fillCol = kColBg;
            uint16_t bdrCol  = kColBorder;
            uint16_t txtCol  = kColDim;
            char glyph[2] = { '?', '\0' };
            if (res == KochFeedback::Correct) {
                fillCol  = 0x0320;
                bdrCol   = kColRxGreen;
                txtCol   = kColRxGreen;
                glyph[0] = koch_.groupTyped(i);
            } else if (res == KochFeedback::Wrong) {
                fillCol  = 0x4000;
                bdrCol   = kColAlertRed;
                txtCol   = kColAlertRed;
                glyph[0] = koch_.groupTyped(i);
            }
            display_.fillRect(bx, boxY, boxW, boxH, fillCol);
            display_.drawRect(bx, boxY, boxW, boxH, bdrCol);
            display_.drawText(bx + 21, boxY + 6, glyph, txtCol, fillCol, 2);
        }
    } else if (ready) {
        display_.drawText(26, 55, "90%+ GOAL MET!", kColRxGreen, kColPanelBg, 1);
        display_.drawText(20, 69, "Press Enter to unlock next", kColText, kColPanelBg, 1);
    } else if (koch_.lastFeedback() == KochFeedback::Correct) {
        display_.drawText(72, 59, "CORRECT!", kColRxGreen, kColPanelBg, 2);
    } else if (koch_.lastFeedback() == KochFeedback::Wrong) {
        display_.drawText(66, 55, "TRY AGAIN", kColAlertRed, kColPanelBg, 2);
        if (koch_.suggestFocus()) {
            display_.drawText(28, 74, "Tip: Del for 2-NEW drill", kColTxAmber, kColPanelBg, 1);
        }
    } else {
        display_.drawText(24, 55, "Listen & type character...", kColText, kColPanelBg, 1);
        display_.drawText(26, 70, "Space:Repeat   Del:2-New", kColDim, kColPanelBg, 1);
    }

    // Cumulative practice time & goal reminder
    uint32_t totSec = koch_.totalSeconds(nowMs);
    char totLine[42];
    if (koch_.suggestFocus()) {
        snprintf(totLine, sizeof(totLine), "Low acc! Press Del for 2-NEW drill");
        display_.drawText(4, 89, totLine, kColTxAmber, kColBg, 1);
    } else {
        snprintf(totLine, sizeof(totLine), "Total:%lum %02lus  Goal:90%%/10  RIG:SAFE",
                 static_cast<unsigned long>(totSec / 60UL),
                 static_cast<unsigned long>(totSec % 60UL));
        display_.drawText(4, 89, totLine, kColDim, kColBg, 1);
    }

    // Controls footer
    display_.drawText(4, 103,
                      koch_.isRunning()
                          ? "Ent:Stop Spc:Rep Fn+G:Trio Fn+O:Ord"
                          : "Ent:Start Fn+G:Trio Fn+O:Ord Fn+R:Rst",
                      kColTxAmber, kColBg, 1);
}

void DisplayUI::render() {
    display_.beginFrame();
    display_.fillScreen(kColBg);

    drawStatusBar();

    switch (activeTab_) {
        case UiTab::Run:        drawRunView(); break;
        case UiTab::Memories:   drawMemoriesView(); break;
        case UiTab::KeyerSetup: drawKeyerSetupView(); break;
        case UiTab::LogBuffer:  drawLogBufferView(); break;
        case UiTab::Gps:        drawGpsView(); break;
        case UiTab::Practice:   drawPracticeView(); break;
        case UiTab::Koch:       drawKochView(); break;
        default: break;
    }

    if (toastMsg_[0] != '\0' && static_cast<int32_t>(sys_.millisNow() - toastUntilMs_) < 0) {
        const int16_t w = display_.width();
        display_.fillRect(20, 56, w - 40, 20, kColTxAmber);
        display_.drawRect(20, 56, w - 40, 20, kColText);
        display_.drawText(28, 62, toastMsg_, 0x0000, kColTxAmber, 1);
    }

    drawFunctionBar();
    display_.endFrame();
}

}  // namespace cw
