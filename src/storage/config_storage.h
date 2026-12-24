#pragma once

#include <stdint.h>
#include "config.h"
#include "keyer/memory_bank.h"
#include "practice/koch_trainer.h"

namespace cw {

class ConfigStorage {
public:
    bool begin();

    bool isSdMounted() const { return sdMounted_; }
    uint32_t sdFreeMB() const;

    // NVS persistence for Keyer & Decoder settings + GPS QTH grid & override mode
    bool loadSettings(KeyerSettings& ks, DecoderSettings& ds);
    bool saveSettings(const KeyerSettings& ks, const DecoderSettings& ds);
    bool loadLastGrid(char outGrid[7], bool& outOverride, uint8_t& outGridLen);
    bool saveLastGrid(const char* grid, bool overrideActive, uint8_t gridLen);
    bool loadStationConfig(char outCall[16], uint8_t& outActiveBank);
    bool saveStationConfig(const char* call, uint8_t activeBank);
    bool loadKochProgress(KochProgress& outProg);
    bool saveKochProgress(const KochProgress& prog);
    bool loadActiveTab(uint8_t& outTab);
    bool saveActiveTab(uint8_t tab);

    // SD Card JSON persistence for 100-slot Activity MemoryBank
    bool loadMemories(MemoryBank& bank);
    bool saveMemories(const MemoryBank& bank);

private:
    bool sdMounted_ = false;
};

}  // namespace cw
