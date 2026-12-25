# ESP32-CW

Ham radio CW keyer, live microphone Morse decoder, and rolling audio QSO logger for the **M5Stack Cardputer-ADV** (ESP32-S3FN8), architected with a Hardware Abstraction Layer (`src/hal/`) for future migration to a custom **ESP32-S3-N16R8 (16 MB Flash / 8 MB PSRAM)** board.

## Screenshots

| `RUN` — Live RX/TX, VU, QTH, Bank & Mode | `MEM` — 100-Slot Activity Memory Banks |
| :---: | :---: |
| ![RUN Screen](docs/images/screen_run.png) | ![MEM Screen](docs/images/screen_mem.png) |

| `KEY` — Keyer & Decoder Settings | `LOG` — Audio Ring Buffer & QSO Export |
| :---: | :---: |
| ![KEY Screen](docs/images/screen_key.png) | ![LOG Screen](docs/images/screen_log.png) |

| `GPS` — Maidenhead QTH & Power Override | `PRC` — 9-Mode CW Practice Trainer |
| :---: | :---: |
| ![GPS Screen](docs/images/screen_gps.png) | ![PRC Screen](docs/images/screen_prc.png) |

| `KCH` — Interactive Koch Method Trainer (ARRL, LCWO & LICW) |
| :---: |
| ![KCH Screen](docs/images/screen_koch.png) |

## Features
- **CW Keyer Core (`src/keyer/`)**: Iambic B, Iambic A, Ultimatic, Straight Key, and Tune modes; 5–70 WPM PARIS timing with period-invariant weight; paddle reverse; paddle break-in; direct QWERTY keyboard-to-CW TX queue; and adjustable 250–990 Hz click-free ES8311 sidetone.
- **100-Slot Activity-Based Non-Volatile Memory Banks**: **10 banks × 10 slots (`M01`–`M100`)** — **`COMMON`**, **`POTA`**, **`SOTA`**, **`FD`**, **`CWT`**, **`SS`**, **`DX`**, **`RAG`**, **`USR1`**, and **`USR2`** — where the active bank's 10 slots map 1-to-1 to **`Fn+1..9, 0`** on `RUN`. Supports on-device editable **`[CALL]`** (NVS), live GPS **`[QTH]`**, automatic time-of-day greeting **`[TOD]`** / **`[GREET]`** / **`[GM]`** (`GM`/`GA`/`GE`), Common-bank shorthand **`[C1]`–`[C0]`**, recursive **`[M01]`–`[M100]`** chaining with cycle protection, beacon mode, keyboard editor, live paddle/straight-key recording, and JSON persistence on microSD (`/cw_config/memories.json`).
- **Live Microphone CW Decoder (`src/decoder/`)**: Gapless 3-buffer ping-pong ES8311 capture (16 kHz decimated to 8 kHz), Hann-windowed Goertzel tone filter with spectral purity broadband rejection, auto-pitch (450–950 Hz) or manual pitch lock, adjustable `RX Sq` (1–9), and adaptive WPM estimation.
- **Pluggable Rolling Audio Ring Buffer & QSO Logger (`src/storage/`)**:
  - **Cardputer-ADV (`SdAudioRingBuffer`)**: 10-minute rolling buffer across 20 rotating 30-second SD segments (`/cw_ring/seg_00.raw`–`seg_19.raw`).
  - **Future ESP32-S3-N16R8 (`PsramAudioRingBuffer`)**: Contiguous in-memory PSRAM ring buffer (`6 MB` ≈ 6.4 min uncompressed PCM, zero continuous SD writes).
  - **One-Key QSO Save (`Fn + L`)**: Exports chronological `/cw_logs/QSO_XXXX.wav`, paired `/cw_logs/QSO_XXXX.txt` RX/TX transcript, and appends to `/cw_logs/logbook.adi` (ADIF 3.1.4 with `<QSO_DATE>`, `<TIME_ON>`, and `<MY_GRIDSQUARE>`).
- **LoRa Cap GPS & Live Maidenhead `QTH` (`src/gps/`)**: Parses NMEA-0183 (`$GxRMC`/`$GxGGA`) on `Serial1` (`RX=GPIO 15`, `TX=GPIO 13`, 115200 baud with 9600 auto-fallback) to compute your 4- or 6-character Maidenhead Grid Square, display live `QTH` / satellites / UTC, stamp ADIF logs, expand `[QTH]` in CW memories, and support manual `QTH` override with SX1262 LoRa cold sleep & GPS standby.
- **CW QSO Practice Mode (`PRC` Tab, `src/practice/qso_words.*`)**: Switch (`M`) between **9 modes** — **500 common QSO words (`WORDS`)**, **POTA**, **SOTA**, **ARRL Field Day (`FD`)**, **CWops CWT (`CWT`)**, **ARRL Sweepstakes (`SS`)**, **DX / Cut-Number Contest (`DX`)**, **Callsign Blitz (`CALLS`)**, and **Ragchew / SKCC (`RAG`)** — with selectable WPM (`5–50`), ARRL Farnsworth (`F`), forward/backward history navigation (`Left`/`Right`), repeat (`Enter`), auto-play (`A`/`Space`), head-copy hide (`H`), reshuffle (`S`), and automatic rig-key safety mute.
- **Interactive Koch Method Trainer (`KCH` Tab, `src/practice/koch_trainer.*`)**: Audio-first copy-by-ear drills using the **ARRL 40-symbol Koch order** (`K M R S U A...`), **LCWO order** (`K M U R E S...`), or **Long Island CW Club (`LICW`) order** (`R E A T I N...`, cycle with `Fn+O`). Plays characters without revealing them on screen, tracks live accuracy and attempts, unlocks the next character once you reach **≥ 90% accuracy across ≥ 10 attempts** (`Enter`), includes a **2-Newest-Characters focus drill (`Del`)** when accuracy dips, persists progress and cumulative practice timer in NVS, and shows the cyan `PR` rig-safe indicator.

## Cardputer-ADV Hardware Connections (LoRa + GPS Cap Compatible)
> **3.3V Logic Warning**: ESP32-S3 GPIOs are **not 5V tolerant** (do not pull `GPIO 1` up to the Grove 5V red wire). Always isolate the transceiver keying line with an optocoupler or Solid-State Relay (e.g., `TLP222A` with a 330 Ω series resistor).

Default mode (`CARDPUTER_GROVE_KEYING = 1`) keeps the entire 14-pin EXT header free for the **Cardputer-ADV LoRa + GPS Cap** — see **[docs/GROVE_KEYING_DONGLE.md](docs/GROVE_KEYING_DONGLE.md)** for the full wiring diagram, schematic, BOM, and bench-test procedure:

| Signal | Connector / Wire | ESP32-S3 GPIO | Notes |
| :--- | :--- | :--- | :--- |
| Paddles / Straight Key | Grove White | `GPIO 1` (ADC) | Internal 3.3V pull-up: `22 kΩ` DIT, `47 kΩ` DAH, `0 Ω` Straight Key to GND |
| Rig Key Output (via SSR) | Grove Yellow | `GPIO 2` | `330 Ω` → SSR/Optocoupler LED → Grove Black (`GND`) |
| Common Ground | Grove Black | `GND` | Paddle common & SSR LED cathode |
| LoRa + GPS Cap | EXT 14-pin | `GPIO 3/4/5/6/13/15` | 100% free (no conflicts) |
| microSD Card (built-in) | SPI | `SCK=40, MISO=39, MOSI=14, CS=12` | Shared SPI bus |

## Keying Modes (`KEY` Tab → `Mode`)
- **Iambic B (`IAM-B`, default)**: Dual-paddle squeeze keying with element memory. Holding both paddles alternates dits and dahs (`.-.-...`), and releasing both paddles mid-element automatically completes **one extra alternating element** (making characters like `C`, `K`, `R`, and `<AR>` require fewer finger movements).
- **Iambic A (`IAM-A`)**: Dual-paddle squeeze keying that alternates dits and dahs while both paddles are held, but **stops immediately** after the current element finishes when both paddles are released—no extra trailing element is inserted.
- **Ultimatic (`ULTI`)**: Dual-paddle mode where squeezing both paddles **repeats the most recently pressed paddle** instead of alternating. Useful for characters with repeated elements like `J` (`.---`), `B` (`-...`), `7` (`--...`), or `8` (`---..`) without lifting the first finger.
- **Straight Key (`STRT`)**: Direct manual pass-through—the keyer output and sidetone follow your straight key (or `DIT` input / `Space` in `RUN` `KEY` mode) directly in real time, letting you form dits, dahs, and spacing entirely by hand. Keyboard typing and memory playback still work when idle.
- **Tune (`TUNE`)**: Holds the keyer output and sidetone **continuously key-down** for adjusting an antenna tuner (ATU), checking SWR, or measuring transmitter power. Toggle anytime with **`Fn + T`** (or stop immediately with **`` ` ``**).

## Cardputer-ADV Controls
- **`Tab`**: Cycle display views (`RUN` → `MEM` → `KEY` → `LOG` → `GPS` → `PRC` → `KCH`)
- **`Fn + ; / . / , / /`**: Up / Down / Left / Right in menus & chapters
- **`Fn + +` / `Fn + -`**: Quick WPM up / down
- **`Fn + 1..9, 0`**: Instantly send Slots `1`–`10` of the active Activity Bank directly from `RUN`
- **`Fn + A`**: Cycle active Activity Memory Bank (`COMMON` → `POTA` → `SOTA` → `FD` → `CWT` → `SS` → `DX` → `RAG` → `USR1` → `USR2`)
- **`Fn + K`**: Cycle `RUN` keyboard input mode (`ALPHA` typing → `PAD` `F`:dit/`J`:dah → `KEY` `Space` straight key)
- **`Fn + M`**: Toggle microphone listening ON / OFF
- **`Fn + L`**: Save rolling audio + CW transcript to `/cw_logs/`
- **`Fn + C`**: Clear active audio ring buffer, transcript, and `RUN` screen (start fresh QSO)
- **`Fn + T`**: Toggle Tune mode (key-down)
- **`` ` ``**: Stop TX / cancel Beacon
- **`MEM` view**: `Enter` send, `E` keyboard edit, `R` paddle record, `B` toggle beacon, `C` clear slot

## Build, Test & Flash (PlatformIO)
```bash
# Run host native unit tests (Morse table, CW keyer FSM, Goertzel DSP, CW decoder, WAV/ring buffer)
pio test -e native

# Build & flash Cardputer-ADV (optionally set your station callsign at build time)
PLATFORMIO_BUILD_FLAGS='-DSTATION_CALLSIGN="\"N0CALL\""' pio run -e cardputer-adv -t upload
```

## Releases & Versioning
This project uses weekly **CalVer** tags (`vYYYY.WW`, e.g., `v2026.52`), matching `LostCoastTrail`. Prebuilt Cardputer-ADV binaries (both app-only and single merged `0x0` images) are published automatically on the [GitHub Releases](https://github.com/mkmccarty/ESP32-CW/releases) page.

## License
Licensed under the **Creative Commons Attribution 4.0 International (CC BY 4.0)** — see [LICENSE](LICENSE) for details.
