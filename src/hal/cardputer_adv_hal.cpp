#if defined(BOARD_CARDPUTER_ADV)

#include "cardputer_adv_hal.h"
#include "board_config.h"
#include <Arduino.h>
#include <driver/rtc_io.h>
#include <math.h>

namespace cw {

namespace {
// Shared mutex serializing ESP32-S3 ADC1 access between GPIO 1 paddles and M5.Power battery reads
SemaphoreHandle_t gAdcMutex = nullptr;

SemaphoreHandle_t adcMutex() {
    if (!gAdcMutex) {
        gAdcMutex = xSemaphoreCreateMutex();
    }
    return gAdcMutex;
}
}  // namespace

// ---------------------------------------------------------------------------
// Keyer Output (Isolated SSR / Optocoupler on Grove GPIO 2 or EXT GPIO 5)
// ---------------------------------------------------------------------------
void CardputerKeyerOutput::begin() {
    if (PIN_RIG_KEY_OUT >= 0) {
        pinMode(PIN_RIG_KEY_OUT, OUTPUT);
    }
    if (PIN_RIG_PTT_OUT >= 0) {
        pinMode(PIN_RIG_PTT_OUT, OUTPUT);
    }
    setKeyDown(false);
    setPtt(false);
}

void CardputerKeyerOutput::setKeyDown(bool down) {
    if (PIN_RIG_KEY_OUT < 0) return;
#if RIG_KEY_ACTIVE_HIGH
    digitalWrite(PIN_RIG_KEY_OUT, down ? HIGH : LOW);
#else
    digitalWrite(PIN_RIG_KEY_OUT, down ? LOW : HIGH);
#endif
}

void CardputerKeyerOutput::setPtt(bool active) {
    if (PIN_RIG_PTT_OUT < 0) return;
    digitalWrite(PIN_RIG_PTT_OUT, active ? HIGH : LOW);
}

// ---------------------------------------------------------------------------
// Paddle / Straight Key Inputs (Grove 1-Pin ADC Ladder OR 2-Pin Digital)
// ---------------------------------------------------------------------------
void CardputerPaddleInput::begin() {
    (void)adcMutex();
#if CARDPUTER_GROVE_KEYING
    pinMode(PIN_PADDLE_ADC, INPUT_PULLUP);
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_PADDLE_ADC, ADC_11db);
    // Keep RTC pull-up enabled on GPIO 1 so unplugged Grove pin stays ~3.16V in ADC mode
    rtc_gpio_pullup_en(static_cast<gpio_num_t>(PIN_PADDLE_ADC));
    rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(PIN_PADDLE_ADC));
#else
    pinMode(PIN_PADDLE_DIT, INPUT_PULLUP);
    pinMode(PIN_PADDLE_DAH, INPUT_PULLUP);
#endif
}

PaddleState CardputerPaddleInput::readPaddles() {
    PaddleState raw;
#if CARDPUTER_GROVE_KEYING
    SemaphoreHandle_t mtx = adcMutex();
    uint32_t mv = 3300;
    if (mtx && xSemaphoreTake(mtx, pdMS_TO_TICKS(5)) == pdTRUE) {
        mv = analogReadMilliVolts(PIN_PADDLE_ADC);
        xSemaphoreGive(mtx);
    }
    raw = decodePaddleLadderMv(static_cast<uint16_t>(mv));
#else
    raw.ditPressed = (digitalRead(PIN_PADDLE_DIT) == LOW);
    raw.dahPressed = (digitalRead(PIN_PADDLE_DAH) == LOW);
#endif

    // 5-tick (5 ms) stability debounce to reject contact bounce & ADC transitions
    if (raw.ditPressed == lastRaw_.ditPressed && raw.dahPressed == lastRaw_.dahPressed) {
        if (stableCount_ < 5) stableCount_++;
        if (stableCount_ >= 5) {
            debounced_ = raw;
        }
    } else {
        lastRaw_     = raw;
        stableCount_ = 0;
    }
    return debounced_;
}

// ---------------------------------------------------------------------------
// ES8311 Audio I/O (Thread-Safe Half-Duplex Sidetone TX / Mic RX)
// ---------------------------------------------------------------------------
void CardputerAudioIO::beginSpeaker16k() {
    auto spkCfg = M5Cardputer.Speaker.config();
    spkCfg.sample_rate   = kToneRate;   // 16000 Hz 1:1 (zero resampling artifacts)
    spkCfg.dma_buf_len   = kToneChunkLen;
    spkCfg.dma_buf_count = 6;
    spkCfg.task_priority = 5;           // Higher than sidetone feeder so DMA never starves
    M5Cardputer.Speaker.config(spkCfg);
    M5Cardputer.Speaker.begin();
    M5Cardputer.Speaker.setChannelVolume(0, 255);
    M5Cardputer.Speaker.setVolume(targetVol_);
    lastAppliedVol_ = targetVol_;
}

void CardputerAudioIO::begin() {
    if (!audioMutex_) {
        audioMutex_ = xSemaphoreCreateMutex();
    }
    beginSpeaker16k();

    xTaskCreatePinnedToCore(
        sidetoneTaskEntry,
        "cw_sidetone",
        3072,
        this,
        3,  // Below Speaker DMA task priority (5)
        nullptr,
        0
    );
}

void CardputerAudioIO::sidetoneTaskEntry(void* arg) {
    static_cast<CardputerAudioIO*>(arg)->runSidetoneLoop();
}

void CardputerAudioIO::runSidetoneLoop() {
    constexpr float    kTwoPi            = 6.28318530718f;
    constexpr float    kPi               = 3.14159265359f;
    constexpr float    kEnvStep          = 1.0f / 96.0f;       // 6 ms raised-cosine ramp at 16 kHz
    constexpr uint32_t kSilentTailSamples = kToneRate * 3;     // 3 s silent keep-alive
    constexpr uint8_t  kWakeLeadInChunks  = 2;                 // 16 ms silent pre-roll on DAC wake

    for (;;) {
        bool wantOn = targetToneOn_;
        if (!wantOn && toneEnv_ <= 0.0f && silentTailRem_ == 0) {
            streamAwake_   = false;
            wakeLeadInRem_ = 0;
            vTaskDelay(pdMS_TO_TICKS(2));
            continue;
        }

        if (audioMutex_) xSemaphoreTake(audioMutex_, portMAX_DELAY);

        if (micActive_) {
            if (wantOn) {
                M5Cardputer.Mic.end();
                micActive_   = false;
                recPrimed_   = false;
                streamAwake_ = false;
                beginSpeaker16k();
            } else {
                toneEnv_       = 0.0f;
                silentTailRem_ = 0;
                streamAwake_   = false;
                wakeLeadInRem_ = 0;
                if (audioMutex_) xSemaphoreGive(audioMutex_);
                vTaskDelay(pdMS_TO_TICKS(4));
                continue;
            }
        }

        uint8_t vol = targetVol_;
        if (vol != lastAppliedVol_) {
            M5Cardputer.Speaker.setVolume(vol);
            lastAppliedVol_ = vol;
        }

        if (wantOn && !streamAwake_) {
            streamAwake_   = true;
            wakeLeadInRem_ = kWakeLeadInChunks;
            tonePhase_     = 0.0f;
            toneEnv_       = 0.0f;
        }

        while (M5Cardputer.Speaker.isPlaying(0) < 2) {
            bool onNow = targetToneOn_;
            if (!onNow && toneEnv_ <= 0.0f && silentTailRem_ == 0) {
                break;
            }

            int16_t* buf = toneBuf_[toneBufIdx_];
            toneBufIdx_ = (toneBufIdx_ + 1) % kPingPongCount;

            if (wakeLeadInRem_ > 0) {
                // Feed silent pre-roll so ES8311 DAC/amp settles at 0 before tone starts
                memset(buf, 0, kToneChunkLen * sizeof(int16_t));
                wakeLeadInRem_--;
                silentTailRem_ = kSilentTailSamples;
                M5Cardputer.Speaker.playRaw(buf, kToneChunkLen, kToneRate, false, 1, 0, false);
                continue;
            }

            float freq = static_cast<float>(targetFreqHz_);
            if (freq < 200.0f) freq = 200.0f;
            if (freq > 2000.0f) freq = 2000.0f;
            float phaseInc = kTwoPi * freq / static_cast<float>(kToneRate);

            for (size_t i = 0; i < kToneChunkLen; ++i) {
                if (onNow) {
                    toneEnv_ += kEnvStep;
                    if (toneEnv_ > 1.0f) toneEnv_ = 1.0f;
                    silentTailRem_ = kSilentTailSamples;
                } else if (toneEnv_ > 0.0f) {
                    toneEnv_ -= kEnvStep;
                    if (toneEnv_ < 0.0f) toneEnv_ = 0.0f;
                } else if (silentTailRem_ > 0) {
                    silentTailRem_--;
                }

                if (toneEnv_ > 0.0f) {
                    float gain = 0.5f * (1.0f - cosf(kPi * toneEnv_));
                    float sample = targetBuzz_
                        ? tanhf(2.6f * (0.55f * sinf(tonePhase_) +
                                        0.30f * sinf(tonePhase_ * 3.0f) +
                                        0.15f * sinf(tonePhase_ * 5.0f)))
                        : sinf(tonePhase_);
                    buf[i] = static_cast<int16_t>(sample * gain * 18000.0f);
                    tonePhase_ += phaseInc;
                    if (tonePhase_ >= kTwoPi) tonePhase_ -= kTwoPi;
                } else {
                    buf[i] = 0;
                    tonePhase_ = 0.0f;
                }
            }

            M5Cardputer.Speaker.playRaw(buf, kToneChunkLen, kToneRate, false, 1, 0, false);
        }

        if (audioMutex_) xSemaphoreGive(audioMutex_);
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

void CardputerAudioIO::setSidetone(bool on, uint16_t freqHz, uint8_t volume) {
    targetFreqHz_ = freqHz;
    if (on) {
        targetVol_ = volume;
    }
    targetToneOn_ = on;
}

void CardputerAudioIO::setToneWaveform(bool buzz) {
    targetBuzz_ = buzz;
}

bool CardputerAudioIO::beginMicRx(uint32_t sampleRate) {
    if (audioMutex_) xSemaphoreTake(audioMutex_, portMAX_DELAY);

    targetToneOn_  = false;
    toneEnv_       = 0.0f;
    silentTailRem_ = 0;
    streamAwake_   = false;
    wakeLeadInRem_ = 0;
    if (M5Cardputer.Speaker.isPlaying(0)) {
        M5Cardputer.Speaker.stop(0);
    }
    if (!micActive_) {
        M5Cardputer.Speaker.end();
        delay(20);
        // Release GPIO 46 (ES8311 ASDOUT) in case M5Unified left it driven as OUTPUT
        gpio_reset_pin(GPIO_NUM_46);
        pinMode(46, INPUT);

        auto micCfg = M5Cardputer.Mic.config();
        micCfg.sample_rate        = sampleRate * 2;  // Run ES8311 at native 16 kHz
        micCfg.over_sampling      = 2;
        micCfg.magnification      = 16;
        micCfg.noise_filter_level = 0;
        micCfg.task_priority      = 4;
        M5Cardputer.Mic.config(micCfg);
        micActive_ = M5Cardputer.Mic.begin();
        if (micActive_) {
            // Balanced ES8311 analog MEMS mic PGA gain (+18 dB) & +8 dB ADC volume
            M5.In_I2C.writeRegister8(0x18, 0x14, 0x16, 100000);
            M5.In_I2C.writeRegister8(0x18, 0x17, 0xCF, 100000);
            // Prime 2-slot ping-pong queue for gapless continuous DMA capture
            recReadIdx_  = 0;
            recWriteIdx_ = 0;
            M5Cardputer.Mic.record(rawBuf_[0], kRawFrameLen, 16000);
            M5Cardputer.Mic.record(rawBuf_[1], kRawFrameLen, 16000);
            recWriteIdx_ = 2;
            recPrimed_   = true;
        }
    }
    bool ok = micActive_;

    if (audioMutex_) xSemaphoreGive(audioMutex_);
    return ok;
}

void CardputerAudioIO::stopMicRx() {
    if (audioMutex_) xSemaphoreTake(audioMutex_, portMAX_DELAY);

    if (micActive_) {
        M5Cardputer.Mic.end();
        micActive_ = false;
        recPrimed_ = false;
        beginSpeaker16k();
    }

    if (audioMutex_) xSemaphoreGive(audioMutex_);
}

size_t CardputerAudioIO::readMicSamples(int16_t* dst, size_t maxSamples) {
    if (!dst || maxSamples == 0) return 0;

    size_t outCount = kRawFrameLen / 2;
    if (outCount > maxSamples) outCount = maxSamples;

    // Wait outside mutex until at least one of the 2 queued DMA buffers has completed
    uint32_t startMs = millis();
    while (M5Cardputer.Mic.isRecording() >= 2 && (millis() - startMs) < 30) {
        vTaskDelay(1);
    }

    if (audioMutex_) xSemaphoreTake(audioMutex_, portMAX_DELAY);
    if (!micActive_ || !recPrimed_) {
        if (audioMutex_) xSemaphoreGive(audioMutex_);
        return 0;
    }

    // Grab the completed buffer and immediately queue the next spare buffer (zero gap!)
    const int16_t* ready = rawBuf_[recReadIdx_];
    recReadIdx_ = (recReadIdx_ + 1) % kPingPongCount;

    M5Cardputer.Mic.record(rawBuf_[recWriteIdx_], kRawFrameLen, 16000);
    recWriteIdx_ = (recWriteIdx_ + 1) % kPingPongCount;

    for (size_t i = 0; i < outCount; ++i) {
        int32_t avg = (static_cast<int32_t>(ready[i * 2]) + static_cast<int32_t>(ready[i * 2 + 1])) / 2;
        dst[i] = static_cast<int16_t>(avg);
    }

    if (audioMutex_) xSemaphoreGive(audioMutex_);
    return outCount;
}

// ---------------------------------------------------------------------------
// Flicker-Free Sprite Display (240x135 ST7789V2)
// ---------------------------------------------------------------------------
void CardputerDisplay::begin() {
    M5Cardputer.Display.setRotation(1);
    M5Cardputer.Display.setBrightness(180);
    canvas_.setColorDepth(16);
    spriteReady_ = (canvas_.createSprite(BOARD_DISPLAY_WIDTH, BOARD_DISPLAY_HEIGHT) != nullptr);
}

int16_t CardputerDisplay::width() const {
    return BOARD_DISPLAY_WIDTH;
}

int16_t CardputerDisplay::height() const {
    return BOARD_DISPLAY_HEIGHT;
}

void CardputerDisplay::beginFrame() {
    // Nothing needed when drawing into offscreen sprite
}

void CardputerDisplay::endFrame() {
    if (spriteReady_) {
        canvas_.pushSprite(&M5Cardputer.Display, 0, 0);
    }
}

void CardputerDisplay::fillScreen(uint16_t color565) {
    if (spriteReady_) canvas_.fillScreen(color565);
    else M5Cardputer.Display.fillScreen(color565);
}

void CardputerDisplay::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color565) {
    if (spriteReady_) canvas_.fillRect(x, y, w, h, color565);
    else M5Cardputer.Display.fillRect(x, y, w, h, color565);
}

void CardputerDisplay::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color565) {
    if (spriteReady_) canvas_.drawRect(x, y, w, h, color565);
    else M5Cardputer.Display.drawRect(x, y, w, h, color565);
}

void CardputerDisplay::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color565) {
    if (spriteReady_) canvas_.drawFastHLine(x, y, w, color565);
    else M5Cardputer.Display.drawFastHLine(x, y, w, color565);
}

void CardputerDisplay::drawText(int16_t x, int16_t y, const char* text, uint16_t fg565, uint16_t bg565, uint8_t textSize) {
    if (!text) return;
    if (spriteReady_) {
        canvas_.setTextSize(textSize);
        canvas_.setTextColor(fg565, bg565);
        canvas_.setCursor(x, y);
        canvas_.print(text);
    } else {
        M5Cardputer.Display.setTextSize(textSize);
        M5Cardputer.Display.setTextColor(fg565, bg565);
        M5Cardputer.Display.setCursor(x, y);
        M5Cardputer.Display.print(text);
    }
}

// ---------------------------------------------------------------------------
// Keyboard Input Mapping (Cardputer 56-Key Layout -> Abstract NavAction)
// ---------------------------------------------------------------------------
bool CardputerInputSource::pollEvent(InputEvent& outEvent) {
    outEvent = {};
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
        return false;
    }

    auto st = M5Cardputer.Keyboard.keysState();

    if (st.tab) {
        outEvent.action = NavAction::TabNext;
        return true;
    }
    if (st.enter) {
        outEvent.action = NavAction::Select;
        return true;
    }
    if (st.del) {
        outEvent.action = NavAction::Back;
        return true;
    }

    // Fn + navigation / radio shortcuts on Cardputer keyboard:
    // ';' = Up, '.' = Down, ',' = Left, '/' = Right
    if (st.fn) {
        for (char c : st.word) {
            switch (c) {
                case ';': outEvent.action = NavAction::Up; return true;
                case '.': outEvent.action = NavAction::Down; return true;
                case ',': outEvent.action = NavAction::Left; return true;
                case '/': outEvent.action = NavAction::Right; return true;
                case 'l':
                case 'L': outEvent.action = NavAction::TriggerLog; return true;
                case 'c':
                case 'C': outEvent.action = NavAction::ClearSession; return true;
                case 'm':
                case 'M': outEvent.action = NavAction::ToggleMic; return true;
                case 'k':
                case 'K': outEvent.action = NavAction::ToggleRunInput; return true;
                case 'a':
                case 'A': outEvent.action = NavAction::CycleActivity; return true;
                case 'o':
                case 'O': outEvent.action = NavAction::KochOrderToggle; return true;
                case 'g':
                case 'G': outEvent.action = NavAction::KochTrioToggle; return true;
                case 'r':
                case 'R': outEvent.action = NavAction::KochReset; return true;
                case 't':
                case 'T': outEvent.action = NavAction::TuneToggle; return true;
                case '`': outEvent.action = NavAction::StopTx; return true;
                case '=':
                case '+': outEvent.action = NavAction::WpmUp; return true;
                case '-':
                case '_': outEvent.action = NavAction::WpmDown; return true;
                case '1': case '2': case '3': case '4': case '5':
                case '6': case '7': case '8': case '9':
                    outEvent.action = NavAction::PlayMemory;
                    outEvent.ch = static_cast<char>(c - '1');  // 0..8 -> M01..M09
                    return true;
                case '0':
                    outEvent.action = NavAction::PlayMemory;
                    outEvent.ch = 9;  // 9 -> M10
                    return true;
                default: break;
            }
        }
    }

    // Regular characters
    for (char c : st.word) {
        if (c == '`') {
            outEvent.action = NavAction::StopTx;
            return true;
        }
        outEvent.action = NavAction::CharTyped;
        outEvent.ch = c;
        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------
// System Telemetry
// ---------------------------------------------------------------------------
uint32_t CardputerSystemInfo::millisNow() const {
    return millis();
}

uint32_t CardputerSystemInfo::microsNow() const {
    return micros();
}

uint8_t CardputerSystemInfo::batteryPercent() const {
    // Cache battery reading every 5 seconds and serialize with ADC1 mutex
    static uint32_t lastReadMs = 0;
    static uint8_t  cachedPct  = 100;
    uint32_t now = millis();
    if (lastReadMs == 0 || (now - lastReadMs) >= 5000) {
        SemaphoreHandle_t mtx = adcMutex();
        if (mtx && xSemaphoreTake(mtx, pdMS_TO_TICKS(20)) == pdTRUE) {
            int32_t lvl = M5Cardputer.Power.getBatteryLevel();
            xSemaphoreGive(mtx);
            if (lvl < 0) lvl = 0;
            if (lvl > 100) lvl = 100;
            cachedPct = static_cast<uint8_t>(lvl);
            lastReadMs = now;
        }
    }
    return cachedPct;
}

}  // namespace cw

#endif  // BOARD_CARDPUTER_ADV
