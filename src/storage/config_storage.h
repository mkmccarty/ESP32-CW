#pragma once

#include <stdint.h>
#include "config.h"
#include "keyer/memory_bank.h"

namespace cw {

class ConfigStorage {
public:
    bool begin();

    bool isSdMounted() const { return sdMounted_; }
    uint32_t sdFreeMB() const;

    // NVS persistence for Keyer & Decoder settings + GPS QTH grid & override mode
    bool loadSettings(KeyerSettings& ks, DecoderSettings& ds);
    bool saveSettings(const KeyerSettings& ks, const DecoderSettings& ds);
    bool loadLastGrid(char outGrid[7], bool& outOverride);
    bool saveLastGrid(const char* grid, bool overrideActive);

    // SD Card JSON persistence for 56-slot IK2 MemoryBank
    bool loadMemories(MemoryBank& bank);
    bool saveMemories(const MemoryBank& bank);

private:
    bool sdMounted_ = false;
};

}  // namespace cw
