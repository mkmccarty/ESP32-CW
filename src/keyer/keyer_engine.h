#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "hal/hal_interfaces.h"

namespace cw {

// Optional keyboard-driven manual keying override (used on RUN tab PAD / KEY modes)
struct ManualKeyOverride {
    bool paddleDit   = false;  // Keyboard DIT paddle (works even if external paddles are Off)
    bool paddleDah   = false;  // Keyboard DAH paddle (works even if external paddles are Off)
    bool straightKey = false;  // Keyboard straight key (direct key-down/up)
};

// Callback invoked when a character finishes transmitting (from keyboard/memory queue or manual keying)
using TxCharCallback = void (*)(char c, void* userCtx);

class KeyerEngine {
public:
    static constexpr size_t kTxQueueSize = 256;

    KeyerEngine(IKeyerOutput& output, IAudioIO& audio);

    void setSettings(const KeyerSettings& settings);
    const KeyerSettings& settings() const { return settings_; }
    KeyerSettings& mutableSettings() { return settings_; }

    void setTxCharCallback(TxCharCallback cb, void* userCtx = nullptr);

    // Must be called frequently (e.g., every 1 ms or faster) with current monotonic micros
    void update(uint32_t nowUs, const PaddleState& rawPaddles,
                const ManualKeyOverride& kbOverride = {});

    // Queue text for automatic CW transmission (keyboard-to-CW or memories)
    bool enqueueChar(char c);
    size_t enqueueText(const char* text);
    void clearTxQueue();
    size_t txQueueLength() const { return txQueueCount_; }

    // Abort any active automatic TX or Tune mode
    void stopAll();

    // Play a short non-keying sidetone alert (e.g., Koch miss buzz)
    void playAlertTone(uint16_t freqHz, uint16_t durationMs, bool buzz = false);

    // Live state queries
    bool isKeyDown() const { return keyDown_; }
    bool isTransmitting(uint32_t nowUs) const;
    bool isSendingAutoText() const { return autoActive_ || txQueueCount_ > 0; }

    // Timing helpers (microseconds)
    uint32_t ditDurationUs() const;
    uint32_t ditMarkUs() const;
    uint32_t dahMarkUs() const;
    uint32_t intraSpaceUs() const;
    uint32_t charGapExtraUs() const;  // Extra gap after 1-dit intraSpace (2*dit standard, stretched for Farnsworth)
    uint32_t wordGapExtraUs() const;  // Extra gap after charGap (4*dit standard, stretched for Farnsworth)

private:
    enum class FsmState : uint8_t {
        Idle = 0,
        MarkDit,
        MarkDah,
        IntraSpace,
        AutoCharGap,
        AutoWordGap
    };

    enum class Element : uint8_t {
        None = 0,
        Dit,
        Dah
    };

    void setKeyOutput(bool down, uint32_t nowUs);
    void startElement(Element el, uint32_t nowUs);
    void handlePaddleUpdate(uint32_t nowUs, bool dit, bool dah);
    void stepAutoText(uint32_t nowUs);
    void stepManualTxDecode(uint32_t nowUs);
    void resetManualTxDecode();
    char popTxQueue();

    IKeyerOutput& output_;
    IAudioIO&     audio_;
    KeyerSettings settings_;

    FsmState state_            = FsmState::Idle;
    Element  currentElement_   = Element::None;
    Element  nextElement_      = Element::None;
    bool     ditMemory_        = false;
    bool     dahMemory_        = false;
    bool     wasSqueezed_      = false;
    bool     prevDit_          = false;
    bool     prevDah_          = false;
    Element  ultimaticLast_    = Element::None;

    uint32_t stateEndUs_       = 0;
    uint32_t lastKeyUpUs_      = 0;
    bool     hasTransmitted_   = false;
    bool     keyDown_          = false;
    bool     kbStraightActive_ = false;
    bool     kbPaddleActive_   = false;

    // Live Morse decoder for manual keying (paddles / straight key -> TX transcript)
    bool     manPrevKeyDown_   = false;
    bool     manHasStarted_    = false;
    bool     manWordSpaceSent_ = false;
    uint32_t manEdgeUs_        = 0;
    char     manSym_[8]        = {};
    size_t   manSymLen_        = 0;

    // Keyboard / memory auto-send FIFO
    char        txQueue_[kTxQueueSize] = {};
    size_t      txQueueHead_           = 0;
    size_t      txQueueTail_           = 0;
    size_t      txQueueCount_          = 0;
    bool        autoActive_            = false;
    const char* autoPattern_           = nullptr;
    size_t      autoPatternIdx_        = 0;
    char        autoCurrentChar_       = 0;

    TxCharCallback txCharCb_  = nullptr;
    void*          txCharCtx_ = nullptr;

    // One-shot non-keying alert tone (used by Koch miss feedback)
    volatile bool alertPending_    = false;
    bool          alertActive_     = false;
    bool          alertBuzz_       = false;
    uint16_t      alertFreqHz_     = 0;
    uint32_t      alertDurationUs_ = 0;
    uint32_t      alertEndUs_      = 0;
};

}  // namespace cw
