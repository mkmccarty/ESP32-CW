#pragma once

#include <stdint.h>

// ============================================================================
// Future Target: Custom ESP32-S3-N16R8 (16MB Flash, 8MB OPI PSRAM)
// ============================================================================
// Placeholder pin map for future hardware migration.

#define BOARD_NAME              "ESP32-S3-N16R8"
#define BOARD_DISPLAY_WIDTH     320
#define BOARD_DISPLAY_HEIGHT    240

#define PIN_PADDLE_DIT          4
#define PIN_PADDLE_DAH          5
#define PIN_RIG_KEY_OUT         6
#define RIG_KEY_ACTIVE_HIGH     1
#define PIN_RIG_PTT_OUT         7

#define PIN_SD_SCK              12
#define PIN_SD_MISO             13
#define PIN_SD_MOSI             11
#define PIN_SD_CS               10

// Audio Ring Buffer Backend Selection (6 MB PSRAM = ~6.4 min uncompressed PCM)
#define AUDIO_RING_USE_PSRAM    1
#define AUDIO_RING_PSRAM_BYTES  (6U * 1024U * 1024U)
#define AUDIO_RING_DEFAULT_SEC  360  // 6 minutes in PSRAM
