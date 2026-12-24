#include "keyer_engine.h"
#include "morse_table.h"
#include <ctype.h>

namespace cw {

namespace {

// Signed wrap-safe comparison for 32-bit microsecond timestamps
inline bool timeReached(uint32_t nowUs, uint32_t targetUs) {
    return static_cast<int32_t>(nowUs - targetUs) >= 0;
}

uint8_t clampU8(uint8_t val, uint8_t lo, uint8_t hi) {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

uint16_t clampU16(uint16_t val, uint16_t lo, uint16_t hi) {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

}  // namespace

KeyerEngine::KeyerEngine(IKeyerOutput& output, IAudioIO& audio)
    : output_(output), audio_(audio) {}

void KeyerEngine::setSettings(const KeyerSettings& settings) {
    settings_ = settings;
    settings_.wpm        = clampU8(settings_.wpm, kMinWpm, kMaxWpm);
    settings_.weightPct  = clampU8(settings_.weightPct, kMinWeightPct, kMaxWeightPct);
    settings_.sidetoneHz = clampU16(settings_.sidetoneHz, kMinSidetoneHz, kMaxSidetoneHz);
}

void KeyerEngine::setTxCharCallback(TxCharCallback cb, void* userCtx) {
    txCharCb_  = cb;
    txCharCtx_ = userCtx;
}

uint32_t KeyerEngine::ditDurationUs() const {
    uint8_t w = clampU8(settings_.wpm, kMinWpm, kMaxWpm);
    return 1200000UL / static_cast<uint32_t>(w);
}

uint32_t KeyerEngine::ditMarkUs() const {
    uint32_t dit = ditDurationUs();
    int32_t delta = (static_cast<int32_t>(dit) * (static_cast<int32_t>(settings_.weightPct) - 50)) / 50;
    int32_t res = static_cast<int32_t>(dit) + delta;
    return (res > 1000) ? static_cast<uint32_t>(res) : 1000UL;
}

uint32_t KeyerEngine::dahMarkUs() const {
    uint32_t dit = ditDurationUs();
    int32_t delta = (static_cast<int32_t>(dit) * (static_cast<int32_t>(settings_.weightPct) - 50)) / 50;
    int32_t res = static_cast<int32_t>(dit * 3UL) + delta;
    return (res > 3000) ? static_cast<uint32_t>(res) : 3000UL;
}

uint32_t KeyerEngine::intraSpaceUs() const {
    uint32_t dit = ditDurationUs();
    int32_t delta = (static_cast<int32_t>(dit) * (static_cast<int32_t>(settings_.weightPct) - 50)) / 50;
    int32_t res = static_cast<int32_t>(dit) - delta;
    return (res > 1000) ? static_cast<uint32_t>(res) : 1000UL;
}

uint32_t KeyerEngine::charGapExtraUs() const {
    uint32_t dit = ditDurationUs();
    if (settings_.farnsworthWpm > 0 && settings_.farnsworthWpm < settings_.wpm) {
        // ARRL Farnsworth formula: ta = (60*c - 37.2*s) / (s*c) seconds; char gap = (3/19)*ta
        float c = static_cast<float>(settings_.wpm);
        float s = static_cast<float>(settings_.farnsworthWpm);
        float taUs = ((60.0f * c - 37.2f * s) / (s * c)) * 1000000.0f;
        float charGapUs = (3.0f / 19.0f) * taUs;
        if (charGapUs > static_cast<float>(dit)) {
            return static_cast<uint32_t>(charGapUs - static_cast<float>(dit));
        }
    }
    return dit * 2UL;
}

uint32_t KeyerEngine::wordGapExtraUs() const {
    uint32_t dit = ditDurationUs();
    if (settings_.farnsworthWpm > 0 && settings_.farnsworthWpm < settings_.wpm) {
        // Word gap = (7/19)*ta; char gap already took (3/19)*ta -> add (4/19)*ta
        float c = static_cast<float>(settings_.wpm);
        float s = static_cast<float>(settings_.farnsworthWpm);
        float taUs = ((60.0f * c - 37.2f * s) / (s * c)) * 1000000.0f;
        return static_cast<uint32_t>((4.0f / 19.0f) * taUs);
    }
    return dit * 4UL;
}

void KeyerEngine::setKeyOutput(bool down, uint32_t nowUs) {
    if (keyDown_ == down) {
        return;
    }
    keyDown_ = down;
    if (down) {
        if (alertActive_) {
            alertActive_ = false;
            audio_.setToneWaveform(false);
        }
        alertPending_ = false;
        hasTransmitted_ = true;
        output_.setPtt(true);
        if (settings_.keyRigEnabled) {
            output_.setKeyDown(true);
        }
        if (!settings_.sidetoneMute) {
            audio_.setSidetone(true, settings_.sidetoneHz, settings_.sidetoneVol);
        }
    } else {
        lastKeyUpUs_ = nowUs;
        output_.setKeyDown(false);
        audio_.setSidetone(false, settings_.sidetoneHz, 0);
    }
}

bool KeyerEngine::isTransmitting(uint32_t nowUs) const {
    if (keyDown_ || autoActive_ || txQueueCount_ > 0 || state_ != FsmState::Idle) {
        return true;
    }
    if (!hasTransmitted_) {
        return false;
    }
    uint32_t hangUs = static_cast<uint32_t>(settings_.hangTimeMs) * 1000UL;
    return !timeReached(nowUs, lastKeyUpUs_ + hangUs);
}

bool KeyerEngine::enqueueChar(char c) {
    if (txQueueCount_ >= kTxQueueSize) {
        return false;
    }
    txQueue_[txQueueTail_] = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    txQueueTail_ = (txQueueTail_ + 1) % kTxQueueSize;
    txQueueCount_++;
    return true;
}

size_t KeyerEngine::enqueueText(const char* text) {
    if (!text) return 0;
    size_t added = 0;
    while (*text) {
        if (!enqueueChar(*text++)) break;
        added++;
    }
    return added;
}

void KeyerEngine::clearTxQueue() {
    txQueueHead_     = 0;
    txQueueTail_     = 0;
    txQueueCount_    = 0;
    autoActive_      = false;
    autoPattern_     = nullptr;
    autoPatternIdx_  = 0;
    autoCurrentChar_ = 0;
}

char KeyerEngine::popTxQueue() {
    if (txQueueCount_ == 0) return 0;
    char c = txQueue_[txQueueHead_];
    txQueueHead_ = (txQueueHead_ + 1) % kTxQueueSize;
    txQueueCount_--;
    return c;
}

void KeyerEngine::stopAll() {
    clearTxQueue();
    resetManualTxDecode();
    ditMemory_        = false;
    dahMemory_        = false;
    wasSqueezed_      = false;
    kbStraightActive_ = false;
    kbPaddleActive_   = false;
    currentElement_   = Element::None;
    nextElement_      = Element::None;
    state_            = FsmState::Idle;
    if (settings_.mode == KeyerMode::Tune) {
        settings_.mode = KeyerMode::IambicB;
    }
    setKeyOutput(false, lastKeyUpUs_);
    if (alertActive_) {
        alertActive_ = false;
        audio_.setToneWaveform(false);
        audio_.setSidetone(false, settings_.sidetoneHz, 0);
    }
    alertPending_ = false;
    output_.setPtt(false);
}

void KeyerEngine::playAlertTone(uint16_t freqHz, uint16_t durationMs, bool buzz) {
    if (durationMs == 0) return;
    if (freqHz < 200) freqHz = 200;
    if (freqHz > 2000) freqHz = 2000;
    alertFreqHz_     = freqHz;
    alertDurationUs_ = static_cast<uint32_t>(durationMs) * 1000UL;
    alertBuzz_       = buzz;
    alertPending_    = true;
}

void KeyerEngine::startElement(Element el, uint32_t nowUs) {
    currentElement_ = el;
    if (el == Element::Dit) {
        state_ = FsmState::MarkDit;
        stateEndUs_ = nowUs + ditMarkUs();
    } else {
        state_ = FsmState::MarkDah;
        stateEndUs_ = nowUs + dahMarkUs();
    }
    setKeyOutput(true, nowUs);
}

void KeyerEngine::handlePaddleUpdate(uint32_t nowUs, bool dit, bool dah) {
    // Track rising edges for Ultimatic priority
    if (dit && !prevDit_) {
        ultimaticLast_ = Element::Dit;
    }
    if (dah && !prevDah_) {
        ultimaticLast_ = Element::Dah;
    }
    prevDit_ = dit;
    prevDah_ = dah;

    // Paddle touch immediately breaks in and cancels queued keyboard/memory TX
    if ((dit || dah) && (autoActive_ || txQueueCount_ > 0)) {
        clearTxQueue();
    }

    // Track squeeze condition during active mark/space for Iambic B
    if (dit && dah && state_ != FsmState::Idle) {
        wasSqueezed_ = true;
    }

    // Latch opposite paddle memory during active mark (Iambic A/B)
    if (state_ == FsmState::MarkDit || state_ == FsmState::MarkDah) {
        if (currentElement_ == Element::Dit && dah) {
            dahMemory_ = true;
        } else if (currentElement_ == Element::Dah && dit) {
            ditMemory_ = true;
        }
    }

    // State transitions
    if (state_ == FsmState::MarkDit || state_ == FsmState::MarkDah) {
        if (timeReached(nowUs, stateEndUs_)) {
            setKeyOutput(false, nowUs);
            state_ = FsmState::IntraSpace;
            stateEndUs_ = nowUs + intraSpaceUs();
        }
        return;
    }

    if (state_ == FsmState::IntraSpace) {
        // Continue latching opposite paddle during intra-element space
        if (currentElement_ == Element::Dit && dah) {
            dahMemory_ = true;
        } else if (currentElement_ == Element::Dah && dit) {
            ditMemory_ = true;
        }

        if (!timeReached(nowUs, stateEndUs_)) {
            return;
        }

        // If auto-text is active, let stepAutoText drive the next element/gap
        if (autoActive_) {
            state_ = FsmState::Idle;
            return;
        }

        // Decide next element based on keying mode
        Element next = Element::None;

        if (settings_.mode == KeyerMode::Ultimatic) {
            if (dit && dah) {
                next = (ultimaticLast_ != Element::None) ? ultimaticLast_ : currentElement_;
            } else if (dit) {
                next = Element::Dit;
            } else if (dah) {
                next = Element::Dah;
            }
        } else {
            // Iambic A or Iambic B
            if (dit && dah) {
                // Both squeezed: alternate
                next = (currentElement_ == Element::Dit) ? Element::Dah : Element::Dit;
            } else if (currentElement_ == Element::Dit) {
                if (dah || dahMemory_) {
                    next = Element::Dah;
                } else if (settings_.mode == KeyerMode::IambicB && wasSqueezed_) {
                    next = Element::Dah;
                } else if (dit) {
                    next = Element::Dit;
                }
            } else if (currentElement_ == Element::Dah) {
                if (dit || ditMemory_) {
                    next = Element::Dit;
                } else if (settings_.mode == KeyerMode::IambicB && wasSqueezed_) {
                    next = Element::Dit;
                } else if (dah) {
                    next = Element::Dah;
                }
            }
        }

        ditMemory_   = false;
        dahMemory_   = false;
        wasSqueezed_ = (dit && dah);

        if (next != Element::None) {
            startElement(next, nowUs);
        } else {
            state_ = FsmState::Idle;
            currentElement_ = Element::None;
        }
        return;
    }

    // Idle state: start from paddles if pressed
    if (state_ == FsmState::Idle && !autoActive_) {
        if (dit && dah) {
            wasSqueezed_ = true;
            if (settings_.mode == KeyerMode::Ultimatic && ultimaticLast_ != Element::None) {
                startElement(ultimaticLast_, nowUs);
            } else {
                startElement(Element::Dit, nowUs);
            }
        } else if (dit) {
            wasSqueezed_ = false;
            startElement(Element::Dit, nowUs);
        } else if (dah) {
            wasSqueezed_ = false;
            startElement(Element::Dah, nowUs);
        }
    }
}

void KeyerEngine::stepAutoText(uint32_t nowUs) {
    if (state_ == FsmState::AutoCharGap || state_ == FsmState::AutoWordGap) {
        if (!timeReached(nowUs, stateEndUs_)) {
            return;
        }
        state_ = FsmState::Idle;
    }

    if (state_ != FsmState::Idle) {
        return;
    }

    // Continue current character's Morse pattern
    if (autoActive_ && autoPattern_ != nullptr) {
        char sym = autoPattern_[autoPatternIdx_];
        if (sym == '.') {
            autoPatternIdx_++;
            startElement(Element::Dit, nowUs);
            return;
        } else if (sym == '-') {
            autoPatternIdx_++;
            startElement(Element::Dah, nowUs);
            return;
        } else {
            // Finished character! Emit callback and insert 2 more dits (total 3 dits char gap)
            if (txCharCb_ && autoCurrentChar_ != 0) {
                txCharCb_(autoCurrentChar_, txCharCtx_);
            }
            autoPattern_     = nullptr;
            autoPatternIdx_  = 0;
            autoCurrentChar_ = 0;
            autoActive_      = (txQueueCount_ > 0);
            state_           = FsmState::AutoCharGap;
            stateEndUs_      = nowUs + charGapExtraUs();
            return;
        }
    }

    // Pull next character from FIFO
    while (txQueueCount_ > 0) {
        char nextChar = popTxQueue();
        if (nextChar == ' ' || nextChar == '\n' || nextChar == '\r' || nextChar == '\t') {
            if (txCharCb_) {
                txCharCb_(' ', txCharCtx_);
            }
            // Word gap = 7 dits total; we already had 3 dits after previous char -> add 4 dits
            autoActive_ = (txQueueCount_ > 0);
            state_      = FsmState::AutoWordGap;
            stateEndUs_ = nowUs + wordGapExtraUs();
            return;
        }

        const char* pat = encodeCharToMorse(nextChar);
        if (pat != nullptr) {
            autoCurrentChar_ = nextChar;
            autoPattern_     = pat;
            autoPatternIdx_  = 0;
            autoActive_      = true;
            // Start first element immediately
            char sym = autoPattern_[autoPatternIdx_++];
            startElement((sym == '.') ? Element::Dit : Element::Dah, nowUs);
            return;
        }
        // Unsupported character: silently skip
    }
    autoActive_ = false;
}

void KeyerEngine::resetManualTxDecode() {
    manPrevKeyDown_   = false;
    manHasStarted_    = false;
    manWordSpaceSent_ = false;
    manEdgeUs_        = 0;
    manSymLen_        = 0;
    manSym_[0]        = '\0';
}

void KeyerEngine::stepManualTxDecode(uint32_t nowUs) {
    if (autoActive_ || txQueueCount_ > 0 || settings_.mode == KeyerMode::Tune) {
        if (manHasStarted_ || manPrevKeyDown_ || manSymLen_ > 0) {
            resetManualTxDecode();
        }
        return;
    }

    uint32_t ditUs = ditDurationUs();
    if (keyDown_ && !manPrevKeyDown_) {
        manPrevKeyDown_   = true;
        manHasStarted_    = true;
        manWordSpaceSent_ = false;
        manEdgeUs_        = nowUs;
    } else if (!keyDown_ && manPrevKeyDown_) {
        uint32_t markUs = nowUs - manEdgeUs_;
        manPrevKeyDown_ = false;
        manEdgeUs_      = nowUs;
        if (manSymLen_ + 1 < sizeof(manSym_)) {
            manSym_[manSymLen_++] = (markUs >= ditUs * 2UL) ? '-' : '.';
            manSym_[manSymLen_]   = '\0';
        }
    } else if (!keyDown_ && manHasStarted_) {
        uint32_t gapUs = nowUs - manEdgeUs_;
        if (manSymLen_ > 0 && gapUs >= (ditUs * 5UL) / 2UL) {
            char decoded = decodeMorseToChar(manSym_);
            if (txCharCb_) {
                txCharCb_(decoded != 0 ? decoded : '?', txCharCtx_);
            }
            manSymLen_ = 0;
            manSym_[0] = '\0';
        }
        if (manSymLen_ == 0 && !manWordSpaceSent_ && gapUs >= ditUs * 6UL) {
            if (txCharCb_) {
                txCharCb_(' ', txCharCtx_);
            }
            manWordSpaceSent_ = true;
            manHasStarted_    = false;
        }
    }
}

void KeyerEngine::update(uint32_t nowUs, const PaddleState& rawPaddles,
                         const ManualKeyOverride& kbOverride) {
    bool rawDit = settings_.paddlesEnabled ? rawPaddles.ditPressed : false;
    bool rawDah = settings_.paddlesEnabled ? rawPaddles.dahPressed : false;
    bool extDit = settings_.paddleSwap ? rawDah : rawDit;
    bool extDah = settings_.paddleSwap ? rawDit : rawDah;

    // Handle Tune mode (continuous key-down)
    if (settings_.mode == KeyerMode::Tune) {
        setKeyOutput(true, nowUs);
        resetManualTxDecode();
        return;
    }

    // Play non-keying alert tone (e.g., Koch miss feedback) when idle
    bool manualInputActive = kbOverride.straightKey || kbOverride.paddleDit ||
                             kbOverride.paddleDah || extDit || extDah;
    if (!manualInputActive && !keyDown_ && state_ == FsmState::Idle &&
        !autoActive_ && txQueueCount_ == 0) {
        if (alertPending_) {
            alertPending_ = false;
            alertActive_  = true;
            alertEndUs_   = nowUs + alertDurationUs_;
            if (!settings_.sidetoneMute) {
                audio_.setToneWaveform(alertBuzz_);
                audio_.setSidetone(true, alertFreqHz_, settings_.sidetoneVol);
            }
            return;
        }
        if (alertActive_) {
            if (timeReached(nowUs, alertEndUs_)) {
                alertActive_ = false;
                audio_.setSidetone(false, settings_.sidetoneHz, 0);
                audio_.setToneWaveform(false);
            } else {
                return;
            }
        }
    }

    // Handle keyboard Straight Key override (RUN KEY mode)
    if (kbOverride.straightKey) {
        if (autoActive_ || txQueueCount_ > 0) {
            clearTxQueue();
        }
        state_            = FsmState::Idle;
        kbStraightActive_ = true;
        kbPaddleActive_   = false;
        setKeyOutput(true, nowUs);
        stepManualTxDecode(nowUs);
        return;
    }
    if (kbStraightActive_) {
        kbStraightActive_ = false;
        setKeyOutput(false, nowUs);
        stepManualTxDecode(nowUs);
        if (!isTransmitting(nowUs)) {
            output_.setPtt(false);
        }
        return;
    }

    if (kbOverride.paddleDit || kbOverride.paddleDah) {
        kbPaddleActive_ = true;
    } else if (state_ == FsmState::Idle) {
        kbPaddleActive_ = false;
    }

    bool dit = extDit || kbOverride.paddleDit;
    bool dah = extDah || kbOverride.paddleDah;

    // Handle hardware Straight Key mode (unless keyboard paddle override is actively driving)
    if (settings_.mode == KeyerMode::Straight && !kbPaddleActive_) {
        if (extDit) {
            if (autoActive_ || txQueueCount_ > 0) {
                clearTxQueue();
            }
            state_ = FsmState::Idle;
            setKeyOutput(true, nowUs);
            stepManualTxDecode(nowUs);
            return;
        }
        if (!autoActive_ && txQueueCount_ == 0 && state_ == FsmState::Idle) {
            setKeyOutput(false, nowUs);
            stepManualTxDecode(nowUs);
            if (!isTransmitting(nowUs)) {
                output_.setPtt(false);
            }
            return;
        }
        // Fall through to allow keyboard/memory auto-send even while in Straight Key mode
    }

    // Run paddle/element state machine
    handlePaddleUpdate(nowUs, dit, dah);

    // Run keyboard/memory auto-text sequencer when idle
    if (state_ == FsmState::Idle || state_ == FsmState::AutoCharGap || state_ == FsmState::AutoWordGap) {
        stepAutoText(nowUs);
    }

    // Live-decode manual keying (paddles or straight key) into TX transcript
    stepManualTxDecode(nowUs);

    // Release PTT after semi-break-in hang time expires
    if (!isTransmitting(nowUs)) {
        output_.setPtt(false);
    }
}

}  // namespace cw
