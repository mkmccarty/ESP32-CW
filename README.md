# ESP32-CW

Ham radio CW memory keyer, live microphone Morse decoder, and rolling audio QSO logger for the **M5Stack Cardputer-ADV** (ESP32-S3FN8), modeled on the **WB9KZY Island Keyer II** and architected with a Hardware Abstraction Layer (`src/hal/`) for future migration to a custom **ESP32-S3-N16R8 (16 MB Flash / 8 MB PSRAM)** board.

## Features
- **Island Keyer II Core (`src/keyer/`)**: Iambic B, Iambic A, Ultimatic, Straight Key, and Tune modes; 5–70 WPM PARIS timing with period-invariant weight; paddle reverse; paddle break-in; direct QWERTY keyboard-to-CW TX queue; and adjustable 250–990 Hz ES8311 sidetone.
- **56-Slot Non-Volatile Memory Bank**: 4 chapters × 14 slots (`M01`–`M56`), recursive `[Mxx]` chaining with cycle protection, beacon mode (configurable interval + power-up auto-start), keyboard editor, live paddle/straight-key recording, and JSON persistence on microSD (`/cw_config/memories.json`) + NVS settings (`cw_cfg`).
- **Live Microphone CW Decoder (`src/decoder/`)**: Gapless 3-buffer ping-pong ES8311 capture (16 kHz decimated to 8 kHz), Hann-windowed Goertzel tone filter with spectral purity broadband rejection, auto-pitch (450–950 Hz) or manual pitch lock, adjustable `RX Sq` (1–9), and adaptive WPM estimation.
- **Pluggable Rolling Audio Ring Buffer & QSO Logger (`src/storage/`)**:
  - **Cardputer-ADV (`SdAudioRingBuffer`)**: 10-minute rolling buffer across 20 rotating 30-second SD segments (`/cw_ring/seg_00.raw`–`seg_19.raw`).
  - **Future ESP32-S3-N16R8 (`PsramAudioRingBuffer`)**: Contiguous in-memory PSRAM ring buffer (`6 MB` ≈ 6.4 min uncompressed PCM, zero continuous SD writes).
  - **One-Key QSO Save (`Fn + L`)**: Exports chronological `/cw_logs/QSO_XXXX.wav`, paired `/cw_logs/QSO_XXXX.txt` RX/TX transcript, and appends to `/cw_logs/logbook.adi` (ADIF 3.1.4).

## Cardputer-ADV Hardware Connections
> **3.3V Logic Warning**: ESP32-S3 GPIOs are **not 5V tolerant**. Always isolate the transceiver keying line with an optocoupler or Solid-State Relay (e.g., `TLP222A` with a 330 Ω series resistor).

| Signal | Connector | ESP32-S3 GPIO |
| :--- | :--- | :--- |
| Paddle DIT / Straight Key | Grove HY2.0-4P | `GPIO 1` (active LOW, internal pull-up) |
| Paddle DAH | Grove HY2.0-4P | `GPIO 2` (active LOW, internal pull-up) |
| Rig Key Output (via SSR/Opto) | EXT 14-pin (Pin 13) | `GPIO 5` |
| Aux / PTT Output | EXT 14-pin (Pin 5) | `GPIO 6` |
| microSD Card (built-in) | SPI | `SCK=40, MISO=39, MOSI=14, CS=12` |

## Cardputer-ADV Controls
- **`Tab`**: Cycle display views (`RUN` → `MEM` → `KEYER` → `LOG`)
- **`Fn + ; / . / , / /`**: Up / Down / Left / Right in menus & chapters
- **`Fn + +` / `Fn + -`**: Quick WPM up / down
- **`Fn + M`**: Toggle microphone listening ON / OFF
- **`Fn + L`**: Save rolling audio + CW transcript to `/cw_logs/`
- **`Fn + T`**: Toggle Tune mode (key-down)
- **`` ` ``**: Stop TX / cancel Beacon
- **`MEM` view**: `Enter` send, `E` keyboard edit, `R` paddle record, `B` toggle beacon, `C` clear slot

## Build, Test & Flash (PlatformIO)
```bash
# Run host native unit tests (Morse table, IK2 keyer FSM, Goertzel DSP, CW decoder, WAV/ring buffer)
pio test -e native

# Build & flash Cardputer-ADV
pio run -e cardputer-adv -t upload
```
