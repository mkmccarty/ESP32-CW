#if !defined(NATIVE_TEST)

#include <Arduino.h>
#include <SPI.h>
#include "board_config.h"
#include "config.h"
#include "keyer/keyer_engine.h"
#include "keyer/memory_bank.h"
#include "decoder/cw_decoder.h"
#include "storage/config_storage.h"
#include "storage/audio_ring.h"
#include "storage/qso_logger.h"
#include "gps/gps_qth.h"
#include "practice/qso_words.h"
#include "practice/koch_trainer.h"
#include "ui/display_ui.h"

#if AUDIO_RING_USE_PSRAM
  #include "storage/psram_audio_ring.h"
#else
  #include "storage/sd_audio_ring.h"
#endif

#if defined(BOARD_CARDPUTER_ADV)
  #include <M5Cardputer.h>
  #include "hal/cardputer_adv_hal.h"
#endif

namespace {

#if defined(BOARD_CARDPUTER_ADV)
cw::CardputerKeyerOutput  gKeyerOut;
cw::CardputerPaddleInput  gPaddleIn;
cw::CardputerAudioIO      gAudioIO;
cw::CardputerDisplay      gDisplay;
cw::CardputerInputSource  gInput;
cw::CardputerSystemInfo   gSysInfo;
#endif

cw::ConfigStorage  gStorage;
cw::MemoryBank     gMemories;
cw::CwDecoder      gDecoder(cw::kAudioSampleRate);
cw::QsoLogger      gLogger;
cw::GpsQthParser   gGps;
cw::PracticeEngine gPractice;
cw::KochTrainer    gKoch;
cw::GpsStatus      gSharedGpsStatus;
bool               gLoraCapDetected = false;

#if AUDIO_RING_USE_PSRAM
cw::PsramAudioRingBuffer gAudioRing(AUDIO_RING_PSRAM_BYTES, cw::kAudioSampleRate);
#else
cw::SdAudioRingBuffer    gAudioRing(cw::kAudioSampleRate);
#endif

cw::KeyerEngine*  gKeyer = nullptr;
cw::DisplayUI*    gUi    = nullptr;

// Lock-free SPSC ring buffers for cross-core UI character delivery
constexpr size_t kCharRingSize = 128;
volatile size_t gRxHead = 0, gRxTail = 0;
char gRxRing[kCharRingSize];

volatile size_t gTxHead = 0, gTxTail = 0;
char gTxRing[kCharRingSize];

cw::DecoderStatus gSharedDecStatus;
volatile bool     gDecoderSettingsDirty = true;

// Cross-core QSO log trigger & clear handshake (UI -> Core 0 -> UI)
volatile bool     gLogRequested   = false;
volatile bool     gClearRequested = false;
volatile bool     gLogResultReady = false;
cw::QsoSaveResult gLogResult;

// Live keyboard paddle / straight-key state (updated in loop(), read by keyerTask)
volatile bool gKbDitPressed      = false;
volatile bool gKbDahPressed      = false;
volatile bool gKbStraightPressed = false;

void pushRingChar(char* ring, volatile size_t& head, volatile size_t& tail, char c) {
    size_t next = (tail + 1) % kCharRingSize;
    if (next != head) {
        ring[tail] = c;
        tail = next;
    }
}

bool popRingChar(char* ring, volatile size_t& head, volatile size_t& tail, char& out) {
    if (head == tail) return false;
    out = ring[head];
    head = (head + 1) % kCharRingSize;
    return true;
}

void onTxCharSent(char c, void* /*ctx*/) {
    if (!gPractice.isActive() && !gKoch.isActive()) {
        pushRingChar(gTxRing, gTxHead, gTxTail, c);
    }
}

void onRxCharDecoded(char c, void* /*ctx*/) {
    pushRingChar(gRxRing, gRxHead, gRxTail, c);
}

void onSettingsChanged(void* /*ctx*/) {
    if (gKeyer && gUi) {
        gStorage.saveSettings(gKeyer->settings(), gUi->decoderSettings());
        gDecoderSettingsDirty = true;
    }
}

void onMemoriesChanged(void* /*ctx*/) {
    gStorage.saveMemories(gMemories);
}

void onLogTrigger(void* /*ctx*/) {
    if (!gStorage.isSdMounted()) {
        if (gUi) gUi->setStatusToast("NO SD CARD INSERTED", 1800);
        return;
    }
    if (!gLogRequested) {
        gLogRequested = true;
        if (gUi) gUi->setStatusToast("SAVING QSO LOG...", 2500);
    }
}

// Probe SX1262 LoRa chip on Cap LoRa-1262 (RST=GPIO 3, CS=GPIO 5) over shared SPI bus
bool detectLoraCap() {
#if defined(BOARD_CARDPUTER_ADV) && CARDPUTER_GROVE_KEYING
    constexpr int kLoraRstPin = 3;
    constexpr int kLoraCsPin  = 5;
    pinMode(kLoraCsPin, OUTPUT);
    digitalWrite(kLoraCsPin, HIGH);
    pinMode(kLoraRstPin, OUTPUT);
    digitalWrite(kLoraRstPin, LOW);
    delay(2);
    digitalWrite(kLoraRstPin, HIGH);
    delay(6);

    // SX1262 ReadRegister(0x0740..0x0741): default LoRa sync word is 0x14 0x24 (or 0x34 0x44)
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(kLoraCsPin, LOW);
    SPI.transfer(0x1D);  // ReadRegister
    SPI.transfer(0x07);  // Addr MSB
    SPI.transfer(0x40);  // Addr LSB
    SPI.transfer(0x00);  // Status/NOP
    uint8_t reg0 = SPI.transfer(0x00);
    uint8_t reg1 = SPI.transfer(0x00);
    digitalWrite(kLoraCsPin, HIGH);
    SPI.endTransaction();

    Serial.printf("[LORA] SX1262 probe 0x0740=0x%02X 0x0741=0x%02X\n", reg0, reg1);
    return (reg0 == 0x14 && reg1 == 0x24) || (reg0 == 0x34 && reg1 == 0x44);
#else
    return false;
#endif
}

// Put Cap LoRa-1262 (SX1262) into cold sleep (<1 uA) & AT6668 GPS into standby to save power
void setLoraGpsLowPower(bool lowPower) {
#if defined(BOARD_CARDPUTER_ADV) && CARDPUTER_GROVE_KEYING
    // SX1262 LoRa CS = GPIO 5 (shared SPI bus with SD card)
    constexpr int kLoraCsPin = 5;
    pinMode(kLoraCsPin, OUTPUT);
    digitalWrite(kLoraCsPin, HIGH);

    if (lowPower) {
        // 1. Put SX1262 LoRa radio into cold sleep (SPI opcode 0x84, 0x00)
        SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
        digitalWrite(kLoraCsPin, LOW);
        SPI.transfer(0x84);  // SetSleep
        SPI.transfer(0x00);  // Cold start, RTC off
        digitalWrite(kLoraCsPin, HIGH);
        SPI.endTransaction();

        // 2. Send CASIC standby command to AT6668 GPS and stop Serial1 UART
        Serial1.print("$PCAS12,65535*1A\r\n");
        Serial1.flush();
        delay(20);
        Serial1.end();
    } else {
        // Wake GPS UART (UART activity wakes AT6668 from standby)
        Serial1.begin(115200, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
        Serial1.print("\r\n");
    }
#else
    (void)lowPower;
#endif
}

void onGpsOverrideChanged(bool overrideOn, const char* grid, uint8_t gridLen, void* /*ctx*/) {
    bool prevOvr = gGps.status().overrideActive;
    gGps.setGridLength(gridLen);
    gGps.setOverride(overrideOn, grid);
    gSharedGpsStatus = gGps.status();
    if (gSharedGpsStatus.hasGrid) {
        char fmtGrid[7];
        gSharedGpsStatus.formatGrid(fmtGrid);
        gMemories.setQthGrid(fmtGrid);
    }
    gStorage.saveLastGrid(gSharedGpsStatus.hasGrid ? gSharedGpsStatus.grid : nullptr,
                          overrideOn, gSharedGpsStatus.gridLength);
    if (overrideOn != prevOvr) {
        setLoraGpsLowPower(overrideOn);
    }
    if (gUi) {
        gUi->setGpsStatus(gSharedGpsStatus);
    }
}

void onStationConfigChanged(const char* call, uint8_t activeBank, void* /*ctx*/) {
    gStorage.saveStationConfig(call, activeBank);
}

void onKochChanged(void* /*ctx*/) {
    gStorage.saveKochProgress(gKoch.exportProgress(millis()));
}

void onActiveTabChanged(cw::UiTab tab, void* /*ctx*/) {
    gStorage.saveActiveTab(static_cast<uint8_t>(tab));
}

void onClearSession(void* /*ctx*/) {
    gLogger.transcript().clear();
    gClearRequested = true;
}

// High-priority keyer task on Core 1 for deterministic Morse timing
void keyerTask(void* /*param*/) {
    for (;;) {
        if (gKeyer) {
            uint32_t nowUs = micros();
            cw::PaddleState paddles = gPaddleIn.readPaddles();
            cw::ManualKeyOverride kbOv;
            kbOv.paddleDit   = gKbDitPressed;
            kbOv.paddleDah   = gKbDahPressed;
            kbOv.straightKey = gKbStraightPressed;

            if ((paddles.ditPressed || paddles.dahPressed ||
                 kbOv.paddleDit || kbOv.paddleDah || kbOv.straightKey) &&
                gMemories.beacon().enabled) {
                gMemories.stopBeacon();
            }

            gKeyer->update(nowUs, paddles, kbOv);

            if (gMemories.isRecordingPaddle()) {
                gMemories.updatePaddleRecord(nowUs, gKeyer->isKeyDown(), gKeyer->ditDurationUs());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

// Core 0 Audio RX Task: ES8311 Mic -> Goertzel CW Decoder + Rolling Ring Buffer + QSO Export
void audioRxTask(void* /*param*/) {
    int16_t pcmFrame[cw::kAudioFrameSamples];
    bool rxRunning = false;

    for (;;) {
        if (!gKeyer || !gUi) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        // Handle pending ring-buffer clear safely on Core 0
        if (gClearRequested) {
            if (rxRunning) {
                gAudioIO.stopMicRx();
                rxRunning = false;
            }
            gAudioRing.clear();
            gDecoder.reset();
            gClearRequested = false;
            continue;
        }

        // Handle pending QSO log save safely on Core 0 (zero SD SPI contention)
        if (gLogRequested) {
            if (rxRunning) {
                gAudioIO.stopMicRx();
                rxRunning = false;
            }
            cw::QsoLogMetadata meta;
            meta.keyerWpm    = gKeyer->settings().wpm;
            meta.rxWpm       = gSharedDecStatus.estimatedWpm;
            meta.rxPitchHz   = gSharedDecStatus.detectedHz;
            meta.lookbackSec = 0;  // Save full buffered window
            snprintf(meta.stationCallsign, sizeof(meta.stationCallsign), "%s", gMemories.stationCallsign());
            meta.gps         = gSharedGpsStatus;

            gLogResult      = gLogger.saveLog(gAudioRing, meta);
            gLogRequested   = false;
            gLogResultReady = true;
            continue;
        }

        if (gDecoderSettingsDirty) {
            gDecoder.setSettings(gUi->decoderSettings());
            gDecoderSettingsDirty = false;
        }

        bool txActive = gKeyer->isTransmitting(micros()) || gMemories.isRecordingPaddle();
        bool wantRx   = gDecoder.settings().enabled && !txActive &&
                        !gPractice.isActive() && !gKoch.isActive();

        if (!wantRx) {
            if (rxRunning) {
                gAudioIO.stopMicRx();
                gDecoder.reset();
                gSharedDecStatus = gDecoder.status();
                gSharedDecStatus.micRunning = false;
                rxRunning = false;
            }
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        if (!rxRunning) {
            rxRunning = gAudioIO.beginMicRx(cw::kAudioSampleRate);
            if (!rxRunning) {
                gSharedDecStatus.micRunning = false;
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
        }

        size_t n = gAudioIO.readMicSamples(pcmFrame, cw::kAudioFrameSamples);
        if (n > 0) {
            gDecoder.processFrame(pcmFrame, n);
            cw::DecoderStatus st = gDecoder.status();
            st.micRunning = true;
            gSharedDecStatus = st;
            gAudioRing.pushSamples(pcmFrame, n);

            static uint32_t lastDiagMs = 0;
            uint32_t nowMs = millis();
            if (nowMs - lastDiagMs >= 1000) {
                lastDiagMs = nowMs;
                int16_t mn = pcmFrame[0], mx = pcmFrame[0];
                for (size_t i = 1; i < n; ++i) {
                    if (pcmFrame[i] < mn) mn = pcmFrame[i];
                    if (pcmFrame[i] > mx) mx = pcmFrame[i];
                }
                Serial.printf("[MIC] board=%d ok=%d min=%d max=%d vu=%u sig=%u tone=%d hz=%u wpm=%u\n",
                              static_cast<int>(M5.getBoard()),
                              rxRunning ? 1 : 0,
                              mn, mx,
                              st.micLevel, st.signalLevel,
                              st.toneDetected ? 1 : 0,
                              st.detectedHz, st.estimatedWpm);
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(2));
        }
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);

#if defined(BOARD_CARDPUTER_ADV)
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);

    gKeyerOut.begin();
    gPaddleIn.begin();
    gAudioIO.begin();
    gDisplay.begin();
#if defined(PIN_GPS_RX) && defined(PIN_GPS_TX)
    Serial1.begin(115200, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
#endif
#endif

    bool sdOk = gStorage.begin();
    gLoraCapDetected = detectLoraCap();

    static cw::KeyerEngine keyer(gKeyerOut, gAudioIO);
    static cw::DisplayUI   ui(gDisplay, keyer, gMemories, gPractice, gKoch, gSysInfo);
    gKeyer = &keyer;
    gUi    = &ui;
    ui.setGpsAvailable(gLoraCapDetected);

    gPractice.shuffle(esp_random());
    gKoch.seed(esp_random());
    cw::KochProgress kp;
    if (gStorage.loadKochProgress(kp)) {
        gKoch.loadProgress(kp);
    }

    cw::KeyerSettings ks;
    cw::DecoderSettings ds;
    gStorage.loadSettings(ks, ds);
    keyer.setSettings(ks);
    ui.setDecoderSettings(ds);
    gDecoder.setSettings(ds);
    gDecoder.setRxCharCallback(onRxCharDecoded, nullptr);

    // Load persisted station callsign ([CALL] macro + ADIF) and active activity bank
    char savedCall[16] = {};
    uint8_t savedBank = 0;
    gStorage.loadStationConfig(savedCall, savedBank);
    gMemories.setStationCallsign(savedCall);
    ui.setActiveBank(savedBank);

    // Seed last known GPS QTH grid, length (4/6) & override state from NVS
    char savedGrid[7] = {};
    bool savedOverride = false;
    uint8_t savedGridLen = 6;
    bool hasSaved = gStorage.loadLastGrid(savedGrid, savedOverride, savedGridLen);
    gGps.setGridLength(savedGridLen);
    if (hasSaved) {
        gGps.setCachedGrid(savedGrid);
    }
    if (savedOverride) {
        gGps.setOverride(true, hasSaved ? savedGrid : nullptr);
        setLoraGpsLowPower(true);
    }
    gSharedGpsStatus = gGps.status();
    if (gSharedGpsStatus.hasGrid) {
        char fmtGrid[7];
        gSharedGpsStatus.formatGrid(fmtGrid);
        gMemories.setQthGrid(fmtGrid);
    }
    ui.setGpsStatus(gSharedGpsStatus);

    if (sdOk) {
        if (!gStorage.loadMemories(gMemories)) {
            gStorage.saveMemories(gMemories);
        }
        gLogger.begin();
    }

    // Start rolling audio ring buffer (PSRAM works without SD; SD ring requires SD)
    if (AUDIO_RING_USE_PSRAM || sdOk) {
        gAudioRing.begin();
    }

    keyer.setTxCharCallback(onTxCharSent, nullptr);
    ui.setSettingsChangedCallback(onSettingsChanged, nullptr);
    ui.setMemoriesChangedCallback(onMemoriesChanged, nullptr);
    ui.setLogTriggerCallback(onLogTrigger, nullptr);
    ui.setClearSessionCallback(onClearSession, nullptr);
    ui.setGpsOverrideCallback(onGpsOverrideChanged, nullptr);
    ui.setStationConfigCallback(onStationConfigChanged, nullptr);
    ui.setKochChangedCallback(onKochChanged, nullptr);
    ui.setActiveTabChangedCallback(onActiveTabChanged, nullptr);

    // Resume on the last active UI tab (falls back to RUN if GPS tab unavailable)
    uint8_t savedTab = 0;
    if (gStorage.loadActiveTab(savedTab)) {
        ui.setActiveTab(static_cast<cw::UiTab>(savedTab));
    }

    cw::RingBufferStatus ringSt;
    ringSt.active        = gAudioRing.isActive();
    ringSt.isPsram       = gAudioRing.isPsramBackend();
    ringSt.bufferedSec   = gAudioRing.bufferedSeconds();
    ringSt.maxSec        = gAudioRing.maxSeconds();
    ringSt.savedLogCount = gLogger.savedCount();
    ringSt.sdFreeMB      = gStorage.sdFreeMB();
    ui.setRingStatus(ringSt);

    if (gMemories.beacon().autoStart && ui.activeTab() != cw::UiTab::Koch &&
        ui.activeTab() != cw::UiTab::Practice) {
        gMemories.startBeacon(gMemories.beacon().slotIndex, millis());
    }

    ui.render();

    // Core 1: Deterministic Keyer Engine
    xTaskCreatePinnedToCore(
        keyerTask,
        "cw_keyer",
        4096,
        nullptr,
        configMAX_PRIORITIES - 2,
        nullptr,
        1
    );

    // Core 0: Live Mic Capture, CW Decoder & Rolling Audio Ring Buffer
    xTaskCreatePinnedToCore(
        audioRxTask,
        "cw_audio_rx",
        8192,
        nullptr,
        3,
        nullptr,
        0
    );
}

void loop() {
#if defined(BOARD_CARDPUTER_ADV)
    M5Cardputer.update();

    // Sample live held keys for RUN tab Keyboard Paddle (F=dit, J=dah) & Straight Key (Space)
    if (gUi && gUi->activeTab() == cw::UiTab::Run && !gUi->isEditingText() &&
        !M5Cardputer.Keyboard.keysState().fn) {
        cw::RunInputMode rm = gUi->runInputMode();
        if (rm == cw::RunInputMode::Paddle) {
            gKbDitPressed      = M5Cardputer.Keyboard.isKeyPressed('f');
            gKbDahPressed      = M5Cardputer.Keyboard.isKeyPressed('j');
            gKbStraightPressed = false;
        } else if (rm == cw::RunInputMode::StraightKey) {
            gKbDitPressed      = false;
            gKbDahPressed      = false;
            gKbStraightPressed = M5Cardputer.Keyboard.isKeyPressed(' ');
        } else {
            gKbDitPressed      = false;
            gKbDahPressed      = false;
            gKbStraightPressed = false;
        }
    } else {
        gKbDitPressed      = false;
        gKbDahPressed      = false;
        gKbStraightPressed = false;
    }
#endif

    cw::InputEvent ev;
    while (gInput.pollEvent(ev)) {
        if (gUi) {
            gUi->handleInput(ev);
        }
    }

    if (gKeyer) {
        gMemories.updateBeacon(millis(), micros(), *gKeyer);
        gPractice.update(millis(), micros(), *gKeyer);
        gKoch.update(millis(), micros(), *gKeyer);
    }

    // Periodically save Koch cumulative practice timer every 30s while actively drilling
    static uint32_t lastKochSaveMs = 0;
    if (gKoch.isRunning() && (millis() - lastKochSaveMs) >= 30000UL) {
        lastKochSaveMs = millis();
        gStorage.saveKochProgress(gKoch.exportProgress(millis()));
    }

#if defined(PIN_GPS_RX) && defined(PIN_GPS_TX)
    // Non-blocking drain of LoRa Cap GPS UART when not in low-power override mode
    if (!gGps.status().overrideActive) {
        for (int i = 0; i < 128 && Serial1.available(); ++i) {
            gGps.feedChar(static_cast<char>(Serial1.read()));
        }
        static bool gTried9600 = false;
        if (!gTried9600 && millis() > 6000 && gGps.status().sentencesRx == 0) {
            gTried9600 = true;
            Serial1.updateBaudRate(9600);
        }
    }
#endif

    // Drain decoded RX & sent TX characters onto Display UI and QSO transcript buffer
    char ch = 0;
    while (popRingChar(gRxRing, gRxHead, gRxTail, ch)) {
        gLogger.transcript().appendRx(ch);
        if (gUi) gUi->appendRxChar(ch);
    }
    while (popRingChar(gTxRing, gTxHead, gTxTail, ch)) {
        gLogger.transcript().appendTx(ch);
        if (gUi) gUi->appendTxChar(ch);
    }

    // Report completed QSO log save on display
    if (gLogResultReady) {
        gLogResultReady = false;
        if (gUi) {
            if (gLogResult.ok) {
                char msg[40];
                snprintf(msg, sizeof(msg), "SAVED QSO_%04lu (%lus)",
                         static_cast<unsigned long>(gLogResult.qsoNumber),
                         static_cast<unsigned long>(gLogResult.audioSec));
                gUi->setStatusToast(msg, 2500);
            } else {
                gUi->setStatusToast("QSO SAVE FAILED", 2000);
            }
        }
    }

    // Periodically refresh live ring buffer telemetry for status bar & LOG view
    static uint32_t lastRingUpdateMs = 0;
    uint32_t nowMs = millis();
    if (nowMs - lastRingUpdateMs >= 500) {
        lastRingUpdateMs = nowMs;
        if (gUi) {
            cw::RingBufferStatus ringSt;
            ringSt.active        = gAudioRing.isActive();
            ringSt.isPsram       = gAudioRing.isPsramBackend();
            ringSt.bufferedSec   = gAudioRing.bufferedSeconds();
            ringSt.maxSec        = gAudioRing.maxSeconds();
            ringSt.savedLogCount = gLogger.savedCount();
            ringSt.sdFreeMB      = gStorage.sdFreeMB();
            gUi->setRingStatus(ringSt);

            gSharedGpsStatus = gGps.status();
            if (!gLoraCapDetected && gSharedGpsStatus.sentencesRx > 0) {
                gLoraCapDetected = true;
                gUi->setGpsAvailable(true);
            }
            gUi->setGpsStatus(gSharedGpsStatus);
            if (gSharedGpsStatus.hasGrid) {
                char fmtGrid[7];
                gSharedGpsStatus.formatGrid(fmtGrid);
                gMemories.setQthGrid(fmtGrid);
            }
            // Maintain free-running UTC clock + longitude timezone for [TOD]/[GREET]/[GM] macro
            static bool     gHasUtcSync      = false;
            static uint32_t gLastUtcSecOfDay = 0;
            static uint32_t gLastUtcSyncMs   = 0;
            static int8_t   gLastTzOffset    = 0;
            if (gSharedGpsStatus.hasTime && strlen(gSharedGpsStatus.utcTime) >= 6) {
                uint32_t hh = static_cast<uint32_t>((gSharedGpsStatus.utcTime[0] - '0') * 10 + (gSharedGpsStatus.utcTime[1] - '0'));
                uint32_t mm = static_cast<uint32_t>((gSharedGpsStatus.utcTime[2] - '0') * 10 + (gSharedGpsStatus.utcTime[3] - '0'));
                uint32_t ss = static_cast<uint32_t>((gSharedGpsStatus.utcTime[4] - '0') * 10 + (gSharedGpsStatus.utcTime[5] - '0'));
                gLastUtcSecOfDay = (hh * 3600UL + mm * 60UL + ss) % 86400UL;
                gLastUtcSyncMs   = nowMs;
                gHasUtcSync      = true;
            }
            if (gSharedGpsStatus.hasFix) {
                gLastTzOffset = cw::estimateTzOffsetHours(gSharedGpsStatus.longitude);
            } else if (gSharedGpsStatus.hasGrid) {
                double approxLon = 0.0;
                if (cw::maidenheadToApproxLon(gSharedGpsStatus.grid, approxLon)) {
                    gLastTzOffset = cw::estimateTzOffsetHours(approxLon);
                }
            }
            if (gHasUtcSync) {
                uint32_t elapsedSec = (nowMs - gLastUtcSyncMs) / 1000UL;
                uint32_t utcSecNow  = (gLastUtcSecOfDay + elapsedSec) % 86400UL;
                uint8_t  utcHour    = static_cast<uint8_t>(utcSecNow / 3600UL);
                uint8_t  localHour  = static_cast<uint8_t>((static_cast<int>(utcHour) + gLastTzOffset + 24) % 24);
                gMemories.setGreeting(cw::MemoryBank::greetingForHour(localHour));
            }
            // Persist to NVS whenever live GPS acquires a new grid square
            static char lastSavedGrid[7] = {};
            if (gSharedGpsStatus.hasFix && !gSharedGpsStatus.overrideActive &&
                strncmp(lastSavedGrid, gSharedGpsStatus.grid, 6) != 0) {
                memcpy(lastSavedGrid, gSharedGpsStatus.grid, 7);
                gStorage.saveLastGrid(lastSavedGrid, false, gSharedGpsStatus.gridLength);
            }
        }
    }

    static uint32_t lastRenderMs = 0;
    if (nowMs - lastRenderMs >= 50) {  // 20 Hz UI refresh
        lastRenderMs = nowMs;
        if (gUi) {
            gUi->setDecoderStatus(gSharedDecStatus);
            gUi->render();
        }
    }

    bool fastKeyPoll = (gUi && gUi->activeTab() == cw::UiTab::Run &&
                        gUi->runInputMode() != cw::RunInputMode::Alpha);
    delay(fastKeyPoll ? 2 : 5);
}

#endif  // !NATIVE_TEST
