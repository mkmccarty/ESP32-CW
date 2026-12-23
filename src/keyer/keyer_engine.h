#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "hal/hal_interfaces.h"

namespace cw {

// Callback invoked when a character finishes transmitting (from keyboard/memory queue)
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
    void update(uint32_t nowUs, const PaddleState& rawPaddles);

    // Queue text for automatic CW transmission (keyboard-to-CW or memories)
    bool enqueueChar(char c);
    size_t enqueueText(const char* text);
    void clearTxQueue();
    size_t txQueueLength() const { return txQueueCount_; }

    // Abort any active automatic TX or Tune mode
    void stopAll();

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
};

}  // namespace cw
