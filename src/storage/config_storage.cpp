#if !defined(NATIVE_TEST)

#include "config_storage.h"
#include "board_config.h"
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>

namespace cw {

namespace {
constexpr const char* kNvsNamespace = "cw_cfg";
}  // namespace

bool ConfigStorage::begin() {
    SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
    sdMounted_ = SD.begin(PIN_SD_CS, SPI, 20000000);
    if (sdMounted_) {
        if (!SD.exists(kPathConfigDir)) {
            SD.mkdir(kPathConfigDir);
        }
        if (!SD.exists(kPathLogsDir)) {
            SD.mkdir(kPathLogsDir);
        }
    }
    return sdMounted_;
}

uint32_t ConfigStorage::sdFreeMB() const {
    if (!sdMounted_) return 0;
    uint64_t total = SD.totalBytes();
    uint64_t used  = SD.usedBytes();
    if (total <= used) return 0;
    return static_cast<uint32_t>((total - used) / (1024ULL * 1024ULL));
}

bool ConfigStorage::loadSettings(KeyerSettings& ks, DecoderSettings& ds) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) {
        return false;
    }

    ks.mode          = static_cast<KeyerMode>(prefs.getUChar("mode", static_cast<uint8_t>(ks.mode)));
    ks.wpm           = prefs.getUChar("wpm", ks.wpm);
    ks.weightPct     = prefs.getUChar("weight", ks.weightPct);
    ks.paddleSwap     = prefs.getBool("pswap", ks.paddleSwap);
    ks.paddlesEnabled = prefs.getBool("pen", ks.paddlesEnabled);
    ks.sidetoneHz    = prefs.getUShort("st_hz", ks.sidetoneHz);
    ks.sidetoneVol   = prefs.getUChar("st_vol", ks.sidetoneVol);
    ks.sidetoneMute  = prefs.getBool("st_mute", ks.sidetoneMute);
    ks.hangTimeMs    = prefs.getUShort("hang_ms", ks.hangTimeMs);
    ks.keyRigEnabled = prefs.getBool("rig_key", ks.keyRigEnabled);

    ds.targetPitchHz = prefs.getUShort("rx_hz", ds.targetPitchHz);
    ds.autoPitch     = prefs.getBool("rx_auto", ds.autoPitch);
    ds.enabled       = prefs.getBool("rx_en", ds.enabled);
    ds.squelch       = prefs.getUChar("rx_sq", ds.squelch);

    prefs.end();
    return true;
}

bool ConfigStorage::saveSettings(const KeyerSettings& ks, const DecoderSettings& ds) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) {
        return false;
    }

    prefs.putUChar("mode", static_cast<uint8_t>(ks.mode));
    prefs.putUChar("wpm", ks.wpm);
    prefs.putUChar("weight", ks.weightPct);
    prefs.putBool("pswap", ks.paddleSwap);
    prefs.putBool("pen", ks.paddlesEnabled);
    prefs.putUShort("st_hz", ks.sidetoneHz);
    prefs.putUChar("st_vol", ks.sidetoneVol);
    prefs.putBool("st_mute", ks.sidetoneMute);
    prefs.putUShort("hang_ms", ks.hangTimeMs);
    prefs.putBool("rig_key", ks.keyRigEnabled);

    prefs.putUShort("rx_hz", ds.targetPitchHz);
    prefs.putBool("rx_auto", ds.autoPitch);
    prefs.putBool("rx_en", ds.enabled);
    prefs.putUChar("rx_sq", ds.squelch);

    prefs.end();
    return true;
}

bool ConfigStorage::loadLastGrid(char outGrid[7], bool& outOverride, uint8_t& outGridLen) {
    if (!outGrid) return false;
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) return false;
    String g = prefs.getString("qth", "");
    outOverride = prefs.getBool("qth_ovr", false);
    uint8_t gl  = prefs.getUChar("qth_len", 6);
    outGridLen  = (gl == 4) ? 4 : 6;
    prefs.end();
    if (g.length() < 4 || g[0] == '-') return false;
    size_t len = g.length();
    if (len > 6) len = 6;
    memcpy(outGrid, g.c_str(), len);
    outGrid[len] = '\0';
    return true;
}

bool ConfigStorage::saveLastGrid(const char* grid, bool overrideActive, uint8_t gridLen) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) return false;
    if (grid && strlen(grid) >= 4 && grid[0] != '-') {
        prefs.putString("qth", grid);
    }
    prefs.putBool("qth_ovr", overrideActive);
    prefs.putUChar("qth_len", (gridLen == 4) ? 4 : 6);
    prefs.end();
    return true;
}

bool ConfigStorage::loadStationConfig(char outCall[16], uint8_t& outActiveBank) {
    if (!outCall) return false;
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) {
        snprintf(outCall, 16, "%s", kStationCallsign);
        outActiveBank = 0;
        return false;
    }
    String c = prefs.getString("call", kStationCallsign);
    uint8_t bank = prefs.getUChar("act_bank", 0);
    prefs.end();

    if (c.length() == 0) c = kStationCallsign;
    snprintf(outCall, 16, "%s", c.c_str());
    outActiveBank = (bank < kMemoryChapters) ? bank : 0;
    return true;
}

bool ConfigStorage::saveStationConfig(const char* call, uint8_t activeBank) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) return false;
    if (call && call[0] != '\0') {
        prefs.putString("call", call);
    }
    prefs.putUChar("act_bank", (activeBank < kMemoryChapters) ? activeBank : 0);
    prefs.end();
    return true;
}

bool ConfigStorage::loadKochProgress(KochProgress& outProg) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) return false;
    uint8_t ord = prefs.getUChar("kch_ord", 0);
    if (ord >= static_cast<uint8_t>(KochOrder::Count)) ord = 0;
    outProg.order       = static_cast<KochOrder>(ord);
    outProg.wpm         = prefs.getUChar("kch_wpm", 20);
    outProg.trioMode    = prefs.getBool("kch_trio", false);
    outProg.focusTwoNew = prefs.getBool("kch_2new", false);

    // Load per-order progress; fall back to legacy single-order keys for the previously active order
    static const char* kStageKeys[3] = { "kch_s0", "kch_s1", "kch_s2" };
    static const char* kOkKeys[3]    = { "kch_c0", "kch_c1", "kch_c2" };
    static const char* kTotKeys[3]   = { "kch_a0", "kch_a1", "kch_a2" };
    static const char* kSecKeys[3]   = { "kch_t0", "kch_t1", "kch_t2" };

    bool hasLegacy = prefs.isKey("kch_stg");
    for (size_t i = 0; i < static_cast<size_t>(KochOrder::Count); ++i) {
        KochOrderStats& st = outProg.stats[i];
        if (prefs.isKey(kStageKeys[i])) {
            st.stage            = prefs.getUChar(kStageKeys[i], KochTrainer::kMinStage);
            st.correct          = prefs.getUShort(kOkKeys[i], 0);
            st.attempts         = prefs.getUShort(kTotKeys[i], 0);
            st.totalPracticeSec = prefs.getULong(kSecKeys[i], 0);
        } else if (hasLegacy && i == ord) {
            st.stage            = prefs.getUChar("kch_stg", KochTrainer::kMinStage);
            st.correct          = prefs.getUShort("kch_ok", 0);
            st.attempts         = prefs.getUShort("kch_tot", 0);
            st.totalPracticeSec = prefs.getULong("kch_sec", 0);
        } else {
            st = {};
        }
    }
    prefs.end();
    return true;
}

bool ConfigStorage::saveKochProgress(const KochProgress& prog) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) return false;
    prefs.putUChar("kch_ord", static_cast<uint8_t>(prog.order));
    prefs.putUChar("kch_wpm", prog.wpm);
    prefs.putBool("kch_trio", prog.trioMode);
    prefs.putBool("kch_2new", prog.focusTwoNew);

    static const char* kStageKeys[3] = { "kch_s0", "kch_s1", "kch_s2" };
    static const char* kOkKeys[3]    = { "kch_c0", "kch_c1", "kch_c2" };
    static const char* kTotKeys[3]   = { "kch_a0", "kch_a1", "kch_a2" };
    static const char* kSecKeys[3]   = { "kch_t0", "kch_t1", "kch_t2" };

    for (size_t i = 0; i < static_cast<size_t>(KochOrder::Count); ++i) {
        const KochOrderStats& st = prog.stats[i];
        prefs.putUChar(kStageKeys[i], st.stage);
        prefs.putUShort(kOkKeys[i], st.correct);
        prefs.putUShort(kTotKeys[i], st.attempts);
        prefs.putULong(kSecKeys[i], st.totalPracticeSec);
    }
    prefs.end();
    return true;
}

bool ConfigStorage::loadActiveTab(uint8_t& outTab) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) {
        outTab = 0;
        return false;
    }
    outTab = prefs.getUChar("last_tab", 0);
    prefs.end();
    return true;
}

bool ConfigStorage::saveActiveTab(uint8_t tab) {
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) return false;
    prefs.putUChar("last_tab", tab);
    prefs.end();
    return true;
}

bool ConfigStorage::loadMemories(MemoryBank& bank) {
    if (!sdMounted_ || !SD.exists(kPathMemories)) {
        return false;
    }

    File f = SD.open(kPathMemories, FILE_READ);
    if (!f) return false;

    size_t sz = f.size();
    if (sz == 0 || sz > 24576) {
        f.close();
        return false;
    }

    char* buf = new (std::nothrow) char[sz + 1];
    if (!buf) {
        f.close();
        return false;
    }

    size_t n = f.readBytes(buf, sz);
    f.close();
    buf[n] = '\0';

    bool ok = bank.deserializeJson(buf, n);
    delete[] buf;
    return ok;
}

bool ConfigStorage::saveMemories(const MemoryBank& bank) {
    if (!sdMounted_) return false;
    if (!SD.exists(kPathConfigDir)) {
        SD.mkdir(kPathConfigDir);
    }

    static constexpr size_t kJsonBufSize = 20480;
    char* buf = new (std::nothrow) char[kJsonBufSize];
    if (!buf) return false;

    size_t len = bank.serializeJson(buf, kJsonBufSize);

    File f = SD.open(kPathMemories, FILE_WRITE);
    if (!f) {
        delete[] buf;
        return false;
    }
    size_t written = f.write(reinterpret_cast<const uint8_t*>(buf), len);
    f.close();
    delete[] buf;
    return (written == len);
}

}  // namespace cw

#endif  // !NATIVE_TEST
