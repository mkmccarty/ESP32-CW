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

// Set to 1 (default) to put both paddles + rig key on the Grove port (GPIO 1 & 2),
// leaving the entire 14-pin EXT header free for the Cardputer-ADV LoRa + GPS Cap.
// Set to 0 to use digital paddles on Grove (GPIO 1/2) + rig key on EXT (GPIO 5/6).
#ifndef CARDPUTER_GROVE_KEYING
#define CARDPUTER_GROVE_KEYING  1
#endif

#if CARDPUTER_GROVE_KEYING
  // Grove White (GPIO 1, internal ~45k pull-up + calibrated ADC):
  //   Open      (~3300 mV) -> idle
  //   47 kOhm   (~1680 mV) -> DAH
  //   22 kOhm   (~1080 mV) -> DIT
  //   22k||47k  (~820 mV)  -> BOTH (squeeze)
  //   0 Ohm     (< 300 mV) -> Straight Key (DIT)
  #define PIN_PADDLE_ADC        1
  #define PIN_PADDLE_DIT        -1
  #define PIN_PADDLE_DAH        -1

  // Grove Yellow (GPIO 2) -> 330 ohm -> SSR / Optocoupler LED -> Grove Black (GND)
  #define PIN_RIG_KEY_OUT       2
  #define RIG_KEY_ACTIVE_HIGH   1
  #define PIN_RIG_PTT_OUT       -1   // Unused (keeps EXT GPIO 6 free for LoRa BUSY)
#else
  #define PIN_PADDLE_ADC        -1
  #define PIN_PADDLE_DIT        1
  #define PIN_PADDLE_DAH        2
  #define PIN_RIG_KEY_OUT       5
  #define RIG_KEY_ACTIVE_HIGH   1
  #define PIN_RIG_PTT_OUT       6
#endif

// Cardputer-ADV LoRa + GPS Cap UART pins (EXT Pins 12 & 14)
#define PIN_GPS_TX              13
#define PIN_GPS_RX              15

// MicroSD Card SPI Bus (built-in slot, shared with EXT Pins 7/9/11)
#define PIN_SD_SCK              40
#define PIN_SD_MISO             39
#define PIN_SD_MOSI             14
#define PIN_SD_CS               12

// Audio Ring Buffer Backend Selection
#define AUDIO_RING_USE_PSRAM    0
#define AUDIO_RING_DEFAULT_SEC  600  // 10 minutes on SD card (20 x 30s segments)
