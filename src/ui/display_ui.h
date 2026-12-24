#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "hal/hal_interfaces.h"
#include "keyer/keyer_engine.h"
#include "keyer/memory_bank.h"
#include "gps/gps_qth.h"
#include "practice/qso_words.h"
#include "practice/koch_trainer.h"

namespace cw {

enum class UiTab : uint8_t {
    Run = 0,
    Memories,
    KeyerSetup,
    LogBuffer,
    Gps,
    Practice,
    Koch,
    Count
};

enum class RunInputMode : uint8_t {
    Alpha = 0,
    Paddle,
    StraightKey
};

// Callbacks for host persistence & QSO log trigger
using VoidCallback = void (*)(void* userCtx);

class DisplayUI {
public:
    static constexpr size_t kLogLines     = 5;
    static constexpr size_t kLogLineChars = 38;

    DisplayUI(IDisplay& display, KeyerEngine& keyer, MemoryBank& memories,
              PracticeEngine& practice, KochTrainer& koch, ISystemInfo& sys);

    void setLogTriggerCallback(VoidCallback cb, void* userCtx = nullptr);
    void setClearSessionCallback(VoidCallback cb, void* userCtx = nullptr);
    void setSettingsChangedCallback(VoidCallback cb, void* userCtx = nullptr);
    void setMemoriesChangedCallback(VoidCallback cb, void* userCtx = nullptr);
    void setKochChangedCallback(VoidCallback cb, void* userCtx = nullptr);
    void setGpsOverrideCallback(void (*cb)(bool overrideOn, const char* grid, uint8_t gridLen, void* ctx), void* userCtx = nullptr);
    void setStationConfigCallback(void (*cb)(const char* call, uint8_t activeBank, void* ctx), void* userCtx = nullptr);
    void setActiveTabChangedCallback(void (*cb)(UiTab tab, void* ctx), void* userCtx = nullptr);

    void setActiveBank(uint8_t bank);
    uint8_t activeBank() const { return memChapter_; }
    void setActiveTab(UiTab tab);

    // Feed live telemetry from decoder & ring buffer
    void setDecoderSettings(const DecoderSettings& ds) { decoderSettings_ = ds; }
    const DecoderSettings& decoderSettings() const { return decoderSettings_; }
    DecoderSettings& mutableDecoderSettings() { return decoderSettings_; }
    void setDecoderStatus(const DecoderStatus& st) { decoderStatus_ = st; }
    void setRingStatus(const RingBufferStatus& st) { ringStatus_ = st; }
    void setGpsStatus(const GpsStatus& st) { gpsStatus_ = st; }
    void setGpsAvailable(bool available);
    bool isGpsAvailable() const { return gpsAvailable_; }

    // Append decoded RX or sent TX characters to the scrolling CW pane
    void appendRxChar(char c);
    void appendTxChar(char c);
    void clearCwScreen();
    void setStatusToast(const char* msg, uint32_t durationMs = 2000);

    // Handle a single UI input event (keyboard or rotary encoder)
    void handleInput(const InputEvent& ev);

    // Redraw the full UI frame (call ~15-20 Hz)
    void render();

    UiTab activeTab() const { return activeTab_; }
    RunInputMode runInputMode() const { return runInputMode_; }
    bool isEditingText() const { return memEditActive_ || qthEditActive_ || callEditActive_; }

private:
    struct CwLine {
        bool isTx = false;
        char text[kLogLineChars + 1] = {};
        size_t len = 0;
    };

    void appendLineChar(bool isTx, char c);
    void drawStatusBar();
    void drawFunctionBar();
    void drawRunView();
    void drawMemoriesView();
    void drawKeyerSetupView();
    void drawLogBufferView();
    void drawGpsView();
    void drawPracticeView();
    void drawKochView();

    void handleRunInput(const InputEvent& ev);
    void handleMemoriesInput(const InputEvent& ev);
    void handleKeyerSetupInput(const InputEvent& ev);
    void handleLogBufferInput(const InputEvent& ev);
    void handleGpsInput(const InputEvent& ev);
    void handlePracticeInput(const InputEvent& ev);
    void handleKochInput(const InputEvent& ev);
    void adjustSetting(int delta);

    void notifySettingsChanged();
    void notifyMemoriesChanged();
    void notifyStationConfigChanged();
    void notifyKochChanged();
    void notifyActiveTabChanged();

    IDisplay&        display_;
    KeyerEngine&     keyer_;
    MemoryBank&      memories_;
    PracticeEngine&  practice_;
    KochTrainer&     koch_;
    ISystemInfo&     sys_;
    DecoderSettings  decoderSettings_;
    DecoderStatus    decoderStatus_;
    RingBufferStatus ringStatus_;
    GpsStatus        gpsStatus_;

    UiTab        activeTab_      = UiTab::Run;
    bool         gpsAvailable_   = true;
    RunInputMode runInputMode_   = RunInputMode::Alpha;
    uint8_t      menuCursor_     = 0;
    uint8_t memChapter_     = 0;  // 0..3
    uint8_t memSlot_        = 0;  // 0..13

    // Interactive keyboard memory editor state
    bool    memEditActive_  = false;
    uint8_t memEditIndex_   = 0;
    char    memEditBuf_[MemoryBank::kMaxSlotLen] = {};
    size_t  memEditLen_     = 0;

    // Interactive manual QTH grid editor state (on GPS tab)
    bool    qthEditActive_  = false;
    char    qthEditBuf_[7]  = {};
    size_t  qthEditLen_     = 0;

    // Interactive station callsign editor state (on KEY tab)
    bool    callEditActive_ = false;
    char    callEditBuf_[16] = {};
    size_t  callEditLen_    = 0;

    CwLine  lines_[kLogLines];
    size_t  lineCount_      = 0;

    char     toastMsg_[40]  = {};
    uint32_t toastUntilMs_  = 0;

    VoidCallback logCb_         = nullptr;
    void*        logCtx_        = nullptr;
    VoidCallback clearCb_       = nullptr;
    void*        clearCtx_      = nullptr;
    VoidCallback settingsCb_    = nullptr;
    void*        settingsCtx_   = nullptr;
    VoidCallback memoriesCb_    = nullptr;
    void*        memoriesCtx_   = nullptr;
    void (*gpsOverrideCb_)(bool, const char*, uint8_t, void*) = nullptr;
    void*        gpsOverrideCtx_ = nullptr;
    void (*stationConfigCb_)(const char*, uint8_t, void*) = nullptr;
    void*        stationConfigCtx_ = nullptr;
    VoidCallback kochCb_        = nullptr;
    void*        kochCtx_       = nullptr;
    void (*tabChangedCb_)(UiTab, void*) = nullptr;
    void*        tabChangedCtx_ = nullptr;
};

}  // namespace cw
