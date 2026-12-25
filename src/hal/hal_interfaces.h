#pragma once

#include <stdint.h>
#include <stddef.h>

namespace cw {

// ============================================================================
// Hardware Abstraction Layer (HAL) Interfaces
// Keeps keyer, DSP decoder, ring buffer, and UI 100% board-agnostic.
// ============================================================================

struct PaddleState {
    bool ditPressed = false;
    bool dahPressed = false;
};

// Decodes a 1-pin ADC resistor-ladder voltage (mV) on a 3.3V GPIO w/ internal ~45k pull-up:
//   Open (>2400 mV)         -> none
//   DAH  (47k, 1350..2400)  -> dah
//   DIT  (22k, 930..1350)   -> dit
//   BOTH (15k, 300..930)    -> dit + dah
//   Straight (0 ohm, <300)  -> dit
inline PaddleState decodePaddleLadderMv(uint16_t mv) {
    if (mv > 2400) return {false, false};
    if (mv > 1350) return {false, true};
    if (mv > 930)  return {true, false};
    if (mv >= 300) return {true, true};
    return {true, false};
}

// Controls physical transceiver keying output (SSR/optocoupler) & optional PTT
class IKeyerOutput {
public:
    virtual ~IKeyerOutput() = default;
    virtual void setKeyDown(bool down) = 0;
    virtual void setPtt(bool active) = 0;
};

// Reads external paddle / straight-key inputs
class IPaddleInput {
public:
    virtual ~IPaddleInput() = default;
    virtual PaddleState readPaddles() = 0;
};

// Controls sidetone output (TX) and microphone capture (RX)
class IAudioIO {
public:
    virtual ~IAudioIO() = default;
    virtual void setSidetone(bool on, uint16_t freqHz, uint8_t volume) = 0;
    virtual void setToneWaveform(bool buzz) { (void)buzz; }
    virtual bool beginMicRx(uint32_t sampleRate) = 0;
    virtual void stopMicRx() = 0;
    virtual size_t readMicSamples(int16_t* dst, size_t maxSamples) = 0;
};

// Abstract UI input events (mapped from Cardputer keyboard OR future rotary encoder)
enum class NavAction : uint8_t {
    None = 0,
    Up,
    Down,
    Left,
    Right,
    Select,     // Enter / Encoder click
    Back,       // Esc / Backspace
    TabNext,    // Tab / Switch view
    WpmUp,      // Quick WPM +1
    WpmDown,    // Quick WPM -1
    TriggerLog,   // Instant QSO Log capture
    ClearSession, // Clear active ring buffer, transcript, and RUN display
    ToggleMic,    // Toggle Mic listening ON/OFF
    ToggleRunInput, // Cycle RUN keyboard mode: ALPHA / PADDLE / KEY
    CycleActivity,  // Cycle active RUN memory bank (COMMON/POTA/SOTA/FD/...)
    KochOrderToggle,// Cycle Koch character order (ARRL / LCWO / LICW)
    KochTrioToggle, // Toggle Koch 3-character TRIO group mode
    KochReset,      // Reset current Koch stage stats
    TuneToggle, // Toggle Tune mode
    StopTx,     // Abort current TX / memory playback
    PlayMemory, // Quick-play memory slot (0-based index in `ch`)
    CharTyped   // Printable ASCII character in `ch`
};

struct InputEvent {
    NavAction action = NavAction::None;
    char      ch     = 0;
};

class IInputSource {
public:
    virtual ~IInputSource() = default;
    virtual bool pollEvent(InputEvent& outEvent) = 0;
};

// Abstract minimal graphics surface for the Display UI
class IDisplay {
public:
    virtual ~IDisplay() = default;
    virtual int16_t width() const = 0;
    virtual int16_t height() const = 0;
    virtual void beginFrame() = 0;
    virtual void endFrame() = 0;
    virtual void fillScreen(uint16_t color565) = 0;
    virtual void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color565) = 0;
    virtual void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color565) = 0;
    virtual void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color565) = 0;
    virtual void drawText(int16_t x, int16_t y, const char* text, uint16_t fg565, uint16_t bg565, uint8_t textSize = 1) = 0;
};

// System telemetry (battery, clock)
class ISystemInfo {
public:
    virtual ~ISystemInfo() = default;
    virtual uint32_t millisNow() const = 0;
    virtual uint32_t microsNow() const = 0;
    virtual uint8_t  batteryPercent() const = 0;
};

}  // namespace cw
