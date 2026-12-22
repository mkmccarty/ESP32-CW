#pragma once

#if defined(BOARD_CARDPUTER_ADV)
  #include "boards/cardputer_adv.h"
#elif defined(BOARD_ESP32S3_N16R8)
  #include "boards/esp32s3_n16r8.h"
#elif defined(NATIVE_TEST)
  #define BOARD_NAME              "NativeTest"
  #define BOARD_DISPLAY_WIDTH     240
  #define BOARD_DISPLAY_HEIGHT    135
  #define AUDIO_RING_USE_PSRAM    0
  #define AUDIO_RING_DEFAULT_SEC  600
#else
  #error "No target board defined! Define BOARD_CARDPUTER_ADV or BOARD_ESP32S3_N16R8."
#endif
