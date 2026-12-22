#pragma once

#include <stdint.h>

// ============================================================================
// M5Stack Cardputer-ADV (Stamp-S3A / ESP32-S3FN8: 8MB Flash, 0MB PSRAM)
// ============================================================================
// CAUTION: All GPIOs are 3.3V logic ONLY (not 5V tolerant).
// Always isolate the rig keying output via an optocoupler or SSR (e.g. TLP222A).

#define BOARD_NAME              "Cardputer-ADV"
#define BOARD_DISPLAY_WIDTH     240
#define BOARD_DISPLAY_HEIGHT    135

// Paddle / Straight Key Inputs (Grove HY2.0-4P port, active LOW w/ pull-up)
// Tip = DIT (or Straight Key), Ring = DAH, Sleeve = GND
#define PIN_PADDLE_DIT          1
#define PIN_PADDLE_DAH          2

// Transceiver Keying Output (EXT 14-pin Header Pin 13 = GPIO 5)
// Drives 330 ohm resistor -> SSR / Optocoupler LED -> GND (EXT Pin 4)
#define PIN_RIG_KEY_OUT         5
#define RIG_KEY_ACTIVE_HIGH     1

// Optional Aux / PTT Output (EXT 14-pin Header Pin 5 = GPIO 6)
#define PIN_RIG_PTT_OUT         6

// MicroSD Card SPI Bus (built-in slot, shared with EXT Pins 7/9/11)
#define PIN_SD_SCK              40
#define PIN_SD_MISO             39
#define PIN_SD_MOSI             14
#define PIN_SD_CS               12

// Audio Ring Buffer Backend Selection
#define AUDIO_RING_USE_PSRAM    0
#define AUDIO_RING_DEFAULT_SEC  600  // 10 minutes on SD card (20 x 30s segments)
