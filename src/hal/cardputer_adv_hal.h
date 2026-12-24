#pragma once

#if defined(BOARD_CARDPUTER_ADV)

#include <M5Cardputer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "hal/hal_interfaces.h"

namespace cw {

class CardputerKeyerOutput : public IKeyerOutput {
public:
    void begin();
    void setKeyDown(bool down) override;
    void setPtt(bool active) override;
};

class CardputerPaddleInput : public IPaddleInput {
public:
    void begin();
    PaddleState readPaddles() override;

private:
    PaddleState lastRaw_     = {};
    PaddleState debounced_   = {};
    uint8_t     stableCount_ = 0;
};

class CardputerAudioIO : public IAudioIO {
public:
    void begin();
    void setSidetone(bool on, uint16_t freqHz, uint8_t volume) override;
    void setToneWaveform(bool buzz) override;
    bool beginMicRx(uint32_t sampleRate) override;
    void stopMicRx() override;
    size_t readMicSamples(int16_t* dst, size_t maxSamples) override;

private:
    static constexpr size_t   kPingPongCount = 3;
    static constexpr size_t   kRawFrameLen   = 96;   // 6 ms at 16 kHz -> 48 samples at 8 kHz
    static constexpr size_t   kToneChunkLen  = 128;  // 8 ms at 16 kHz (matches native 16 kHz Speaker DMA)
    static constexpr uint32_t kToneRate      = 16000;

    static void sidetoneTaskEntry(void* arg);
    void runSidetoneLoop();
    void beginSpeaker16k();

    SemaphoreHandle_t audioMutex_ = nullptr;
    bool     micActive_      = false;

    // Click-free 1:1 16 kHz pure-sine raised-cosine sidetone state
    volatile bool     targetToneOn_   = false;
    volatile bool     targetBuzz_     = false;
    volatile uint16_t targetFreqHz_   = 700;
    volatile uint8_t  targetVol_      = 128;
    uint8_t           lastAppliedVol_ = 255;
    float             tonePhase_      = 0.0f;
    float             toneEnv_        = 0.0f;
    uint32_t          silentTailRem_  = 0;
    uint8_t           wakeLeadInRem_  = 0;
    bool              streamAwake_    = false;
    int16_t           toneBuf_[kPingPongCount][kToneChunkLen] = {};
    uint8_t           toneBufIdx_     = 0;

    int16_t  rawBuf_[kPingPongCount][kRawFrameLen] = {};
    uint8_t  recWriteIdx_    = 0;
    uint8_t  recReadIdx_     = 0;
    bool     recPrimed_      = false;
};

class CardputerDisplay : public IDisplay {
public:
    void begin();
    int16_t width() const override;
    int16_t height() const override;
    void beginFrame() override;
    void endFrame() override;
    void fillScreen(uint16_t color565) override;
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color565) override;
    void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color565) override;
    void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color565) override;
    void drawText(int16_t x, int16_t y, const char* text, uint16_t fg565, uint16_t bg565, uint8_t textSize = 1) override;

private:
    M5Canvas canvas_;
    bool spriteReady_ = false;
};

class CardputerInputSource : public IInputSource {
public:
    bool pollEvent(InputEvent& outEvent) override;
};

class CardputerSystemInfo : public ISystemInfo {
public:
    uint32_t millisNow() const override;
    uint32_t microsNow() const override;
    uint8_t  batteryPercent() const override;
};

}  // namespace cw

#endif  // BOARD_CARDPUTER_ADV
