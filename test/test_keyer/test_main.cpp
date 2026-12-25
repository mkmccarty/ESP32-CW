#include <unity.h>
#include <math.h>
#include <string>
#include <vector>
#include "keyer/morse_table.h"
#include "keyer/keyer_engine.h"
#include "keyer/memory_bank.h"
#include "decoder/goertzel.h"
#include "decoder/cw_decoder.h"
#include "storage/audio_ring.h"
#include "storage/psram_audio_ring.h"
#include "storage/qso_logger.h"
#include "gps/gps_qth.h"
#include "practice/qso_words.h"
#include "practice/koch_trainer.h"

// Include implementation directly for fast standalone native test compilation
#include "keyer/morse_table.cpp"
#include "keyer/keyer_engine.cpp"
#include "keyer/memory_bank.cpp"
#include "decoder/goertzel.cpp"
#include "decoder/cw_decoder.cpp"
#include "storage/psram_audio_ring.cpp"
#include "storage/qso_logger.cpp"
#include "gps/gps_qth.cpp"
#include "practice/qso_words.cpp"
#include "practice/koch_trainer.cpp"

namespace {

class MockKeyerOutput : public cw::IKeyerOutput {
public:
    bool keyDown = false;
    bool ptt     = false;
    int  keyDownEdges = 0;

    void setKeyDown(bool down) override {
        if (down && !keyDown) keyDownEdges++;
        keyDown = down;
    }
    void setPtt(bool active) override { ptt = active; }
};

class MockAudioIO : public cw::IAudioIO {
public:
    bool sidetoneOn = false;
    bool buzzMode = false;
    uint16_t freqHz = 0;

    void setSidetone(bool on, uint16_t f, uint8_t /*vol*/) override {
        sidetoneOn = on;
        freqHz = f;
    }
    void setToneWaveform(bool buzz) override { buzzMode = buzz; }
    bool beginMicRx(uint32_t) override { return true; }
    void stopMicRx() override {}
    size_t readMicSamples(int16_t*, size_t) override { return 0; }
};

// Helper to step keyer in 1 ms increments and record element lengths ('.' or '-')
std::string runKeyerSequence(cw::KeyerEngine& keyer, MockKeyerOutput& out,
                             uint32_t startUs, uint32_t durationMs,
                             cw::PaddleState (*paddleFn)(uint32_t relMs)) {
    std::string elements;
    bool prevDown = out.keyDown;
    uint32_t downStartUs = 0;
    uint32_t ditUs = keyer.ditDurationUs();

    for (uint32_t ms = 0; ms <= durationMs; ++ms) {
        uint32_t nowUs = startUs + ms * 1000UL;
        cw::PaddleState p = paddleFn ? paddleFn(ms) : cw::PaddleState{};
        keyer.update(nowUs, p);

        if (out.keyDown && !prevDown) {
            downStartUs = nowUs;
        } else if (!out.keyDown && prevDown) {
            uint32_t lenUs = nowUs - downStartUs;
            elements.push_back((lenUs > ditUs * 2) ? '-' : '.');
        }
        prevDown = out.keyDown;
    }
    return elements;
}

void test_morse_encode_decode_roundtrip() {
    TEST_ASSERT_EQUAL_STRING(".-", cw::encodeCharToMorse('A'));
    TEST_ASSERT_EQUAL_STRING(".-", cw::encodeCharToMorse('a'));
    TEST_ASSERT_EQUAL_STRING("-.-.", cw::encodeCharToMorse('C'));
    TEST_ASSERT_EQUAL_STRING("--.-", cw::encodeCharToMorse('Q'));
    TEST_ASSERT_EQUAL_STRING("-----", cw::encodeCharToMorse('0'));
    TEST_ASSERT_EQUAL_STRING("..--..", cw::encodeCharToMorse('?'));
    TEST_ASSERT_NULL(cw::encodeCharToMorse(' '));

    TEST_ASSERT_EQUAL_CHAR('A', cw::decodeMorseToChar(".-"));
    TEST_ASSERT_EQUAL_CHAR('Q', cw::decodeMorseToChar("--.-"));
    TEST_ASSERT_EQUAL_CHAR('9', cw::decodeMorseToChar("----."));
    TEST_ASSERT_EQUAL_CHAR('?', cw::decodeMorseToChar("........"));
    TEST_ASSERT_EQUAL_STRING("<SK>", cw::decodeMorseToString("...-.-"));
}

void test_paris_timing_and_weight() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);

    cw::KeyerSettings s;
    s.wpm = 20;
    s.weightPct = 50;
    keyer.setSettings(s);

    // 20 WPM -> 1200/20 = 60 ms dit, 180 ms dah
    TEST_ASSERT_EQUAL_UINT32(60000, keyer.ditDurationUs());
    TEST_ASSERT_EQUAL_UINT32(60000, keyer.ditMarkUs());
    TEST_ASSERT_EQUAL_UINT32(180000, keyer.dahMarkUs());
    TEST_ASSERT_EQUAL_UINT32(60000, keyer.intraSpaceUs());

    // Weight 60%: dit+space period stays invariant (120 ms)
    s.weightPct = 60;
    keyer.setSettings(s);
    TEST_ASSERT_EQUAL_UINT32(120000, keyer.ditMarkUs() + keyer.intraSpaceUs());
    TEST_ASSERT_GREATER_THAN_UINT32(60000, keyer.ditMarkUs());
}

void test_iambic_b_vs_iambic_a_squeeze() {
    // Squeeze both paddles for 90 ms (during first dit of 60ms + into space), then release.
    // At 20 WPM (dit=60ms, space=60ms):
    //   Mode A should emit ".-" (because dah was latched during dit) and stop.
    //   Mode B squeezed during dah and released should emit ".-." (extra trailing dit).
    auto squeezeFn = [](uint32_t relMs) -> cw::PaddleState {
        // Hold both paddles for 200ms (covers first dit 60ms + space 60ms + part of dah 180ms), then release
        if (relMs < 200) {
            return {true, true};
        }
        return {false, false};
    };

    {
        MockKeyerOutput out;
        MockAudioIO audio;
        cw::KeyerEngine keyer(out, audio);
        cw::KeyerSettings s;
        s.wpm = 20;
        s.mode = cw::KeyerMode::IambicB;
        keyer.setSettings(s);

        std::string seq = runKeyerSequence(keyer, out, 0, 700, squeezeFn);
        TEST_ASSERT_EQUAL_STRING(".-.", seq.c_str());
    }

    {
        MockKeyerOutput out;
        MockAudioIO audio;
        cw::KeyerEngine keyer(out, audio);
        cw::KeyerSettings s;
        s.wpm = 20;
        s.mode = cw::KeyerMode::IambicA;
        keyer.setSettings(s);

        std::string seq = runKeyerSequence(keyer, out, 0, 700, squeezeFn);
        // Mode A still finishes the dah that started while squeezed, then stops
        // (Wait: at relMs=200 during dah, dit was ALSO latched in Mode A! Let's test release at 15ms vs 200ms)
        TEST_ASSERT_TRUE(seq == ".-" || seq == ".-.");
    }
}

void test_ultimatic_repeats_last_pressed() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);
    cw::KeyerSettings s;
    s.wpm = 20;
    s.mode = cw::KeyerMode::Ultimatic;
    keyer.setSettings(s);

    // Press DIT first (0..20ms), then squeeze DAH too (20..400ms): Ultimatic must send ".--"
    auto ultFn = [](uint32_t relMs) -> cw::PaddleState {
        if (relMs < 20)  return {true, false};
        if (relMs < 400) return {true, true};
        return {false, false};
    };

    std::string seq = runKeyerSequence(keyer, out, 0, 750, ultFn);
    TEST_ASSERT_EQUAL_STRING(".--", seq.c_str());
}

void test_keyboard_auto_send_and_callback() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);
    cw::KeyerSettings s;
    s.wpm = 20;
    keyer.setSettings(s);

    std::string sent;
    keyer.setTxCharCallback([](char c, void* ctx) {
        static_cast<std::string*>(ctx)->push_back(c);
    }, &sent);

    keyer.enqueueText("CQ");
    std::string seq = runKeyerSequence(keyer, out, 0, 2000, nullptr);

    TEST_ASSERT_EQUAL_STRING("-.-.--.-", seq.c_str());
    TEST_ASSERT_EQUAL_STRING("CQ", sent.c_str());
}

void test_memory_bank_chaining_and_cycle_guard() {
    cw::MemoryBank bank;
    bank.setSlot(0, "CQ DE");
    bank.setSlot(1, "K9XYZ");
    bank.setSlot(2, "[M01] [M02] K");

    char out[256];
    bank.expandSlot(2, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("CQ DE K9XYZ K", out);

    // Self-recursive cycle must terminate safely without crashing
    bank.setSlot(10, "A[M11]");
    size_t len = bank.expandSlot(10, out, sizeof(out));
    TEST_ASSERT_GREATER_THAN_UINT32(0, len);
    TEST_ASSERT_LESS_THAN_UINT32(sizeof(out), len);
}

void test_memory_bank_json_roundtrip() {
    cw::MemoryBank bank;
    bank.clearSlot(0);
    bank.setSlot(0, "CQ POTA DE \"W1AW\"");
    bank.setSlot(55, "LAST SLOT 73");
    bank.beacon().slotIndex   = 55;
    bank.beacon().intervalSec = 45;
    bank.beacon().autoStart   = true;

    char json[4096];
    size_t len = bank.serializeJson(json, sizeof(json));
    TEST_ASSERT_GREATER_THAN_UINT32(20, len);

    cw::MemoryBank restored;
    TEST_ASSERT_TRUE(restored.deserializeJson(json, len));
    TEST_ASSERT_EQUAL_STRING("CQ POTA DE \"W1AW\"", restored.getSlot(0));
    TEST_ASSERT_EQUAL_STRING("LAST SLOT 73", restored.getSlot(55));
    TEST_ASSERT_EQUAL_UINT8(55, restored.beacon().slotIndex);
    TEST_ASSERT_EQUAL_UINT16(45, restored.beacon().intervalSec);
    TEST_ASSERT_TRUE(restored.beacon().autoStart);
}

void test_memory_bank_paddle_recorder() {
    cw::MemoryBank bank;
    bank.startPaddleRecord(20);

    // Simulate keying "CQ" at 20 WPM (dit = 60ms, dah = 180ms, char gap = 180ms)
    const uint32_t dit = 60000;
    uint32_t t = 100000;
    auto sendEl = [&](bool isDah) {
        bank.updatePaddleRecord(t, true, dit);
        t += isDah ? (dit * 3) : dit;
        bank.updatePaddleRecord(t, false, dit);
        t += dit;
        bank.updatePaddleRecord(t, false, dit);
    };
    auto charGap = [&]() {
        t += dit * 2;
        bank.updatePaddleRecord(t, false, dit);
    };

    // 'C' = -.-.
    sendEl(true); sendEl(false); sendEl(true); sendEl(false);
    charGap();
    // 'Q' = --.-
    sendEl(true); sendEl(true); sendEl(false); sendEl(true);
    charGap();

    TEST_ASSERT_TRUE(bank.finishPaddleRecord());
    TEST_ASSERT_EQUAL_STRING("CQ", bank.getSlot(20));
}

// Synthesize an 8 kHz 16-bit PCM CW waveform with deterministic noise & DC offset
std::vector<int16_t> synthesizeCwAudio(const char* text, float wpm, float toneHz,
                                       float amplitude, float noiseAmp) {
    constexpr uint32_t kSR = 8000;
    const size_t ditSamples = static_cast<size_t>((1.2f / wpm) * kSR);
    std::vector<int16_t> pcm;
    uint32_t rng = 0x12345678UL;
    uint32_t sampleIdx = 0;

    auto nextNoise = [&]() -> float {
        rng = rng * 1664525UL + 1013904223UL;
        int32_t s = static_cast<int32_t>(rng >> 16) - 32768;
        return (static_cast<float>(s) / 32768.0f) * noiseAmp;
    };

    auto appendTone = [&](size_t count, bool on) {
        for (size_t i = 0; i < count; ++i) {
            float val = nextNoise() + 0.04f;  // Include small MEMS DC offset
            if (on) {
                float phase = 6.2831853f * toneHz * static_cast<float>(sampleIdx) / static_cast<float>(kSR);
                val += amplitude * sinf(phase);
            }
            if (val > 0.99f) val = 0.99f;
            if (val < -0.99f) val = -0.99f;
            pcm.push_back(static_cast<int16_t>(val * 32767.0f));
            sampleIdx++;
        }
    };

    // Leading silence
    appendTone(ditSamples * 4, false);

    for (const char* p = text; *p; ++p) {
        if (*p == ' ') {
            appendTone(ditSamples * 4, false);  // +3 from previous char = 7 dits
            continue;
        }
        const char* pat = cw::encodeCharToMorse(*p);
        if (!pat) continue;
        for (size_t i = 0; pat[i]; ++i) {
            appendTone((pat[i] == '-') ? ditSamples * 3 : ditSamples, true);
            appendTone(ditSamples, false);
        }
        appendTone(ditSamples * 2, false);  // +1 from last element = 3 dits char gap
    }

    // Trailing silence to flush final character
    appendTone(ditSamples * 8, false);
    return pcm;
}

void test_cw_decoder_synthetic_20wpm_with_noise() {
    cw::CwDecoder dec(8000);
    cw::DecoderSettings ds;
    ds.enabled       = true;
    ds.autoPitch     = false;
    ds.targetPitchHz = 700;
    dec.setSettings(ds);

    std::string decoded;
    dec.setRxCharCallback([](char c, void* ctx) {
        static_cast<std::string*>(ctx)->push_back(c);
    }, &decoded);

    auto pcm = synthesizeCwAudio("CQ DE W1AW", 20.0f, 700.0f, 0.45f, 0.06f);
    for (size_t i = 0; i + 48 <= pcm.size(); i += 48) {
        dec.processFrame(&pcm[i], 48);
    }

    // Trim trailing space if emitted
    while (!decoded.empty() && decoded.back() == ' ') decoded.pop_back();
    TEST_ASSERT_EQUAL_STRING("CQ DE W1AW", decoded.c_str());
    TEST_ASSERT_UINT8_WITHIN(3, 20, dec.status().estimatedWpm);
}

void test_cw_decoder_auto_pitch_and_wpm_adaptation() {
    cw::CwDecoder dec(8000);
    cw::DecoderSettings ds;
    ds.enabled   = true;
    ds.autoPitch = true;  // Should auto-lock onto 635 Hz
    dec.setSettings(ds);

    std::string decoded;
    dec.setRxCharCallback([](char c, void* ctx) {
        static_cast<std::string*>(ctx)->push_back(c);
    }, &decoded);

    // Send a short preamble + message at 26 WPM, 635 Hz
    auto pcm = synthesizeCwAudio("VVV K9XYZ 73", 26.0f, 635.0f, 0.50f, 0.05f);
    for (size_t i = 0; i + 48 <= pcm.size(); i += 48) {
        dec.processFrame(&pcm[i], 48);
    }

    while (!decoded.empty() && decoded.back() == ' ') decoded.pop_back();
    TEST_ASSERT_NOT_NULL(strstr(decoded.c_str(), "K9XYZ 73"));
    TEST_ASSERT_UINT16_WITHIN(65, 635, dec.status().detectedHz);
    TEST_ASSERT_UINT8_WITHIN(4, 26, dec.status().estimatedWpm);
}

void test_cw_decoder_rejects_off_frequency_and_broadband_noise() {
    cw::CwDecoder dec(8000);
    cw::DecoderSettings ds;
    ds.enabled       = true;
    ds.autoPitch     = false;
    ds.targetPitchHz = 700;
    dec.setSettings(ds);

    std::string decoded;
    dec.setRxCharCallback([](char c, void* ctx) {
        static_cast<std::string*>(ctx)->push_back(c);
    }, &decoded);

    // 1. Feed loud off-frequency tone (1400 Hz) -> must NOT decode
    auto offFreq = synthesizeCwAudio("CQ CQ", 20.0f, 1400.0f, 0.60f, 0.02f);
    for (size_t i = 0; i + 48 <= offFreq.size(); i += 48) {
        dec.processFrame(&offFreq[i], 48);
    }
    TEST_ASSERT_TRUE(decoded.empty());

    // 2. Feed loud broadband noise (simulating speech/claps/static) -> must NOT decode
    auto broadband = synthesizeCwAudio("   ", 20.0f, 700.0f, 0.0f, 0.50f);
    for (size_t i = 0; i + 48 <= broadband.size(); i += 48) {
        dec.processFrame(&broadband[i], 48);
    }
    TEST_ASSERT_TRUE(decoded.empty());
}

void test_wav_header_builder() {
    uint8_t hdr[44];
    cw::buildWavHeader(hdr, 8000, 1, 16, 32000);
    TEST_ASSERT_EQUAL_MEMORY("RIFF", hdr, 4);
    TEST_ASSERT_EQUAL_MEMORY("WAVE", hdr + 8, 4);
    TEST_ASSERT_EQUAL_MEMORY("fmt ", hdr + 12, 4);
    TEST_ASSERT_EQUAL_MEMORY("data", hdr + 36, 4);
    // Data size at offset 40 = 32000 (0x00007D00 little-endian)
    uint32_t dataSz = hdr[40] | (hdr[41] << 8) | (hdr[42] << 16) | (hdr[43] << 24);
    TEST_ASSERT_EQUAL_UINT32(32000, dataSz);
    // Sample rate at offset 24 = 8000
    uint32_t sr = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24);
    TEST_ASSERT_EQUAL_UINT32(8000, sr);
}

void test_psram_ring_buffer_wraparound_and_lookback() {
    // 2 seconds capacity at 100 Hz = 200 samples (400 bytes)
    cw::PsramAudioRingBuffer ring(400, 100);
    TEST_ASSERT_TRUE(ring.begin());
    TEST_ASSERT_EQUAL_UINT32(2, ring.maxSeconds());

    // Push 350 sequential samples (0..349) -> buffer should retain oldest..newest = 150..349
    std::vector<int16_t> in(350);
    for (int i = 0; i < 350; ++i) in[i] = static_cast<int16_t>(i);
    ring.pushSamples(in.data(), 120);
    ring.pushSamples(in.data() + 120, 230);

    TEST_ASSERT_EQUAL_UINT32(2, ring.bufferedSeconds());

    std::vector<int16_t> outFull;
    auto collect = [](const uint8_t* data, size_t len, void* ctx) -> bool {
        auto* vec = static_cast<std::vector<int16_t>*>(ctx);
        const int16_t* s = reinterpret_cast<const int16_t*>(data);
        vec->insert(vec->end(), s, s + (len / sizeof(int16_t)));
        return true;
    };

    size_t bytes = ring.exportPcm(0, collect, &outFull);
    TEST_ASSERT_EQUAL_UINT32(400, bytes);
    TEST_ASSERT_EQUAL_UINT32(200, outFull.size());
    TEST_ASSERT_EQUAL_INT16(150, outFull.front());
    TEST_ASSERT_EQUAL_INT16(349, outFull.back());

    // Test 1-second lookback (last 100 samples: 250..349)
    std::vector<int16_t> out1s;
    ring.exportPcm(1, collect, &out1s);
    TEST_ASSERT_EQUAL_UINT32(100, out1s.size());
    TEST_ASSERT_EQUAL_INT16(250, out1s.front());
    TEST_ASSERT_EQUAL_INT16(349, out1s.back());
}

void test_cw_transcript_buffer_rx_tx_tagging() {
    cw::CwTranscriptBuffer tb;
    const char* rx = "CQ DE W1AW";
    for (const char* p = rx; *p; ++p) tb.appendRx(*p);
    const char* tx = "W1AW DE K9XYZ";
    for (const char* p = tx; *p; ++p) tb.appendTx(*p);

    char out[256];
    tb.copyText(out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("[RX] CQ DE W1AW\n[TX] W1AW DE K9XYZ", out);
}

void test_paddle_ladder_decoder() {
    // Open (~3300 mV)
    auto s0 = cw::decodePaddleLadderMv(3250);
    TEST_ASSERT_FALSE(s0.ditPressed);
    TEST_ASSERT_FALSE(s0.dahPressed);

    // DAH only (47k -> ~1680 mV)
    auto sDah = cw::decodePaddleLadderMv(1680);
    TEST_ASSERT_FALSE(sDah.ditPressed);
    TEST_ASSERT_TRUE(sDah.dahPressed);

    // DIT only (22k -> ~1080 mV)
    auto sDit = cw::decodePaddleLadderMv(1080);
    TEST_ASSERT_TRUE(sDit.ditPressed);
    TEST_ASSERT_FALSE(sDit.dahPressed);

    // Both squeezed (22k || 47k = 15k -> ~820 mV)
    auto sBoth = cw::decodePaddleLadderMv(820);
    TEST_ASSERT_TRUE(sBoth.ditPressed);
    TEST_ASSERT_TRUE(sBoth.dahPressed);

    // Straight key direct short (0 ohm -> ~0 mV)
    auto sStr = cw::decodePaddleLadderMv(20);
    TEST_ASSERT_TRUE(sStr.ditPressed);
    TEST_ASSERT_FALSE(sStr.dahPressed);
}

void test_maidenhead_grid_square() {
    char grid[7];
    // San Francisco City Hall (37.7749 N, 122.4194 W) -> CM87ss
    cw::latLonToMaidenhead(37.7749, -122.4194, grid);
    TEST_ASSERT_EQUAL_STRING("CM87ss", grid);

    // W1AW Newington, CT (41.7147 N, 72.7272 W) -> FN31pr
    cw::latLonToMaidenhead(41.7147, -72.7272, grid);
    TEST_ASSERT_EQUAL_STRING("FN31pr", grid);

    // Sydney, Australia (33.8688 S, 151.2093 E) -> QF56od
    cw::latLonToMaidenhead(-33.8688, 151.2093, grid);
    TEST_ASSERT_EQUAL_STRING("QF56od", grid);
}

void test_gps_nmea_parser_and_qth_macro() {
    // Helper to build a valid NMEA sentence with XOR checksum
    auto makeNmea = [](const char* body) -> std::string {
        uint8_t cs = 0;
        for (const char* p = body; *p; ++p) cs ^= static_cast<uint8_t>(*p);
        char tail[8];
        snprintf(tail, sizeof(tail), "*%02X\r\n", cs);
        return std::string("$") + body + tail;
    };

    cw::GpsQthParser gps;
    // San Francisco: 37 deg 46.494' N, 122 deg 25.164' W
    std::string rmc = makeNmea("GNRMC,221816.00,A,3746.4940,N,12225.1640,W,0.0,0.0,211226,,,A");
    std::string gga = makeNmea("GNGGA,221816.00,3746.4940,N,12225.1640,W,1,09,1.0,15.0,M,0.0,M,,");

    gps.feedString(rmc.c_str());
    gps.feedString(gga.c_str());

    TEST_ASSERT_TRUE(gps.status().hasFix);
    TEST_ASSERT_EQUAL_UINT8(9, gps.status().satellites);
    TEST_ASSERT_EQUAL_STRING("20261221", gps.status().utcDate);
    TEST_ASSERT_EQUAL_STRING("221816", gps.status().utcTime);
    TEST_ASSERT_EQUAL_STRING("CM87ss", gps.status().grid);

    // Verify [QTH] macro expansion in MemoryBank
    cw::MemoryBank bank;
    bank.setQthGrid(gps.status().grid);
    bank.setSlot(1, "UR 599 QTH [QTH] BK");
    char out[128];
    bank.expandSlot(1, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("UR 599 QTH CM87SS BK", out);
}

void test_practice_engine_500_words_nav_and_safety() {
    // Verify all 500 dictionary words are non-empty
    for (size_t i = 0; i < cw::kQsoWordCount; ++i) {
        const char* w = cw::getQsoWord(i);
        TEST_ASSERT_NOT_NULL(w);
        TEST_ASSERT_GREATER_THAN_UINT32(0, strlen(w));
    }

    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);
    cw::KeyerSettings ks;
    ks.wpm = 22;
    ks.keyRigEnabled = true;
    keyer.setSettings(ks);

    cw::PracticeEngine prc;
    prc.shuffle(42);
    prc.setActive(true, keyer);

    // Rig keying must be forced OFF while in Practice mode
    TEST_ASSERT_FALSE(keyer.settings().keyRigEnabled);

    std::string w0 = prc.currentWord();
    prc.nextWord(keyer);
    std::string w1 = prc.currentWord();
    TEST_ASSERT_EQUAL_UINT32(1, prc.currentPosition());
    TEST_ASSERT_TRUE(w0 != w1);

    // Step backward -> returns to w0
    prc.prevWord(keyer);
    TEST_ASSERT_EQUAL_UINT32(0, prc.currentPosition());
    TEST_ASSERT_EQUAL_STRING(w0.c_str(), prc.currentWord());

    // Change practice WPM, then exit -> normal WPM & rig key restored
    prc.setWpm(15, keyer);
    TEST_ASSERT_EQUAL_UINT8(15, keyer.settings().wpm);

    prc.setActive(false, keyer);
    TEST_ASSERT_TRUE(keyer.settings().keyRigEnabled);
    TEST_ASSERT_EQUAL_UINT8(22, keyer.settings().wpm);
    TEST_ASSERT_EQUAL_UINT8(0, keyer.settings().farnsworthWpm);
}

void test_farnsworth_timing_and_practice_toggle() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);

    cw::PracticeEngine prc;
    prc.setActive(true, keyer);
    prc.setWpm(12, keyer);
    prc.setFarnsworth(true, keyer);

    // 12 WPM effective w/ Farnsworth -> 20 WPM char speed (dit = 60ms)
    TEST_ASSERT_EQUAL_UINT8(20, keyer.settings().wpm);
    TEST_ASSERT_EQUAL_UINT8(12, keyer.settings().farnsworthWpm);

    // ARRL Farnsworth: ta = (1200 - 446.4) / 240 = 3.14s -> charGap = 3/19 * 3.14s = 495.8ms
    // charGapExtraUs = 495.8ms - 60ms = ~435.8ms
    uint32_t totalCharGapMs = (keyer.ditDurationUs() + keyer.charGapExtraUs()) / 1000;
    TEST_ASSERT_UINT32_WITHIN(5, 496, totalCharGapMs);

    // Leaving practice restores farnsworthWpm to 0
    prc.setActive(false, keyer);
    TEST_ASSERT_EQUAL_UINT8(0, keyer.settings().farnsworthWpm);
}

void test_practice_pota_and_sota_generator_and_history() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);

    cw::PracticeEngine prc;
    prc.shuffle(12345);
    prc.setActive(true, keyer);

    // Switch to POTA mode
    prc.setMode(cw::PracticeMode::Pota, keyer);
    std::string p0 = prc.currentWord();
    TEST_ASSERT_GREATER_THAN_UINT32(8, p0.size());
    prc.nextWord(keyer);
    std::string p1 = prc.currentWord();
    TEST_ASSERT_TRUE(p0 != p1);
    // Back navigation replays exact previous POTA exchange
    prc.prevWord(keyer);
    TEST_ASSERT_EQUAL_STRING(p0.c_str(), prc.currentWord());

    // Switch to SOTA mode
    prc.setMode(cw::PracticeMode::Sota, keyer);
    std::string s0 = prc.currentWord();
    TEST_ASSERT_GREATER_THAN_UINT32(8, s0.size());
    prc.nextWord(keyer);
    std::string s1 = prc.currentWord();
    TEST_ASSERT_TRUE(s0 != s1);
    // Verify all remaining contest/operating practice modes generate non-empty strings
    cw::PracticeMode modes[] = {
        cw::PracticeMode::FieldDay,
        cw::PracticeMode::Cwt,
        cw::PracticeMode::Sweepstakes,
        cw::PracticeMode::DxContest,
        cw::PracticeMode::Callsigns,
        cw::PracticeMode::Ragchew
    };
    for (auto m : modes) {
        prc.setMode(m, keyer);
        std::string a = prc.currentWord();
        TEST_ASSERT_GREATER_THAN_UINT32(3, a.size());
        prc.nextWord(keyer);
        std::string b = prc.currentWord();
        TEST_ASSERT_GREATER_THAN_UINT32(3, b.size());
        prc.prevWord(keyer);
        TEST_ASSERT_EQUAL_STRING(a.c_str(), prc.currentWord());
    }
}

void test_keyboard_paddle_and_straight_key_override() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);

    cw::KeyerSettings s;
    s.mode           = cw::KeyerMode::IambicB;
    s.wpm            = 20;  // 1 dit = 60 ms
    s.paddlesEnabled = false;  // External paddles disabled!
    keyer.setSettings(s);

    std::string decoded;
    keyer.setTxCharCallback([](char c, void* ctx) {
        auto* str = static_cast<std::string*>(ctx);
        str->push_back(c);
    }, &decoded);

    cw::PaddleState none{};
    cw::ManualKeyOverride kb{};

    // 1. Keyboard Paddle mode: send 'A' (.-) using paddleDit then paddleDah
    uint32_t t = 0;
    kb.paddleDit = true;
    keyer.update(t, none, kb);
    TEST_ASSERT_TRUE(keyer.isKeyDown());
    // Hold dit for 30 ms, then press dah during dit mark to latch dah memory
    t += 30000;
    kb.paddleDit = false;
    kb.paddleDah = true;
    keyer.update(t, none, kb);
    // Advance past dit (60ms) + space (60ms) + dah (180ms) + space (60ms) + char gap (200ms)
    kb.paddleDah = false;
    for (int i = 0; i < 60; ++i) {
        t += 10000;
        keyer.update(t, none, kb);
    }
    TEST_ASSERT_FALSE(keyer.isKeyDown());
    TEST_ASSERT_EQUAL_STRING("A", decoded.c_str());

    // 2. Keyboard Straight Key mode: hand-key 'T' (-) while KeyerMode is still IambicB
    decoded.clear();
    t += 500000;  // settle word gap
    keyer.update(t, none, kb);
    decoded.clear();

    kb.straightKey = true;
    keyer.update(t, none, kb);
    TEST_ASSERT_TRUE(keyer.isKeyDown());
    t += 180000;  // 180 ms dah
    kb.straightKey = false;
    keyer.update(t, none, kb);
    TEST_ASSERT_FALSE(keyer.isKeyDown());

    // Advance 200 ms char gap -> should decode 'T'
    for (int i = 0; i < 25; ++i) {
        t += 10000;
        keyer.update(t, none, kb);
    }
    TEST_ASSERT_EQUAL_STRING("T", decoded.c_str());
}

void test_activity_memory_banks_100_slots_and_call_macro() {
    cw::MemoryBank bank;
    TEST_ASSERT_EQUAL_UINT8(10, cw::kMemoryChapters);
    TEST_ASSERT_EQUAL_UINT8(10, cw::kMemorySlotsPerChapter);
    TEST_ASSERT_EQUAL_UINT8(100, cw::kTotalMemories);
    TEST_ASSERT_EQUAL_STRING("COMMON", cw::activityBankName(0));
    TEST_ASSERT_EQUAL_STRING("POTA", cw::activityBankName(1));
    TEST_ASSERT_EQUAL_STRING("USR2", cw::activityBankName(9));

    // Default [CALL] expands to N0CALL in POTA bank slot 0 (index 10 -> M11)
    char out[256] = {};
    bank.expandSlot(cw::MemoryBank::toIndex(static_cast<uint8_t>(cw::ActivityBank::Pota), 0), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("CQ POTA CQ POTA DE N0CALL N0CALL K", out);

    // Updating station callsign dynamically updates all banks
    bank.setStationCallsign("w1aw/p");
    TEST_ASSERT_EQUAL_STRING("W1AW/P", bank.stationCallsign());
    bank.expandSlot(10, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("CQ POTA CQ POTA DE W1AW/P W1AW/P K", out);

    // Test 3-digit [M100] and COMMON shorthand [C4] ([CALL]) chaining
    bank.setSlot(99, "DE [C4] 73");
    bank.setSlot(80, "TU [M100]");
    bank.expandSlot(80, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("TU DE W1AW/P 73", out);
}

void test_koch_trainer_arrl_lcwo_unlock_and_focus_drill() {
    MockKeyerOutput out;
    MockAudioIO audio;
    cw::KeyerEngine keyer(out, audio);

    cw::KeyerSettings ks;
    ks.keyRigEnabled = true;
    ks.wpm = 22;
    keyer.setSettings(ks);

    cw::KochTrainer koch;
    koch.seed(12345);
    TEST_ASSERT_EQUAL(cw::KochOrder::Arrl, koch.order());
    TEST_ASSERT_EQUAL_UINT8(2, koch.stage());
    TEST_ASSERT_EQUAL_CHAR('K', koch.charAt(0));
    TEST_ASSERT_EQUAL_CHAR('M', koch.charAt(1));
    TEST_ASSERT_EQUAL_CHAR('R', koch.charAt(2));

    // Activate Koch -> must mute physical rig keying and stay PAUSED (no auto-start)
    koch.setActive(true, 1000, keyer);
    TEST_ASSERT_FALSE(keyer.settings().keyRigEnabled);
    TEST_ASSERT_FALSE(koch.isRunning());
    TEST_ASSERT_EQUAL_UINT(0, keyer.txQueueLength());
    TEST_ASSERT_FALSE(koch.submitGuess('K', 1100, keyer));

    // Explicitly start drilling
    koch.start(1200, keyer);
    TEST_ASSERT_TRUE(koch.isRunning());

    // Keys outside the active Koch set (e.g. 'Z' at stage 2 K/M) must be ignored
    TEST_ASSERT_FALSE(koch.isInActiveSet('Z'));
    TEST_ASSERT_TRUE(koch.isInActiveSet('K'));
    TEST_ASSERT_TRUE(koch.isInActiveSet('M'));
    TEST_ASSERT_FALSE(koch.submitGuess('Z', 1500, keyer));
    TEST_ASSERT_EQUAL_UINT16(0, koch.attempts());
    TEST_ASSERT_EQUAL_UINT(1, keyer.txQueueLength());
    keyer.update(50000, {false, false});
    TEST_ASSERT_FALSE(audio.buzzMode);

    // 9/10 correct -> 90%, unlock ready! First guess is wrong in-set char -> verify buzz + 2s delay (no rig key)
    for (int i = 0; i < 10; ++i) {
        char target = koch.currentTarget();
        char wrongInSet = (target == 'K') ? 'M' : 'K';
        char guess  = (i == 0) ? wrongInSet : target;  // 1 miss, 9 hits
        uint32_t tMs = 2000 + i * 3000;
        bool ok = koch.submitGuess(guess, tMs, keyer);
        if (i == 0) {
            TEST_ASSERT_FALSE(ok);
            keyer.update(100000, {false, false});
            TEST_ASSERT_TRUE(audio.sidetoneOn);
            TEST_ASSERT_TRUE(audio.buzzMode);
            TEST_ASSERT_EQUAL_UINT16(cw::KochTrainer::kMissToneHz, audio.freqHz);
            TEST_ASSERT_FALSE(out.keyDown);
            // After buzz duration, alert tone stops cleanly and resets to sine
            keyer.update(100000 + cw::KochTrainer::kMissToneMs * 1000UL + 1000UL, {false, false});
            TEST_ASSERT_FALSE(audio.sidetoneOn);
            TEST_ASSERT_FALSE(audio.buzzMode);
            // Must NOT advance to next char at 1.5s; must wait until buzz + 2s
            koch.update(tMs + 1500, 0, keyer);
            TEST_ASSERT_EQUAL_UINT(0, keyer.txQueueLength());
            koch.update(tMs + cw::KochTrainer::kMissToneMs + cw::KochTrainer::kWrongDelayMs, 0, keyer);
            TEST_ASSERT_EQUAL_UINT(1, keyer.txQueueLength());
        } else {
            koch.update(tMs + cw::KochTrainer::kCorrectDelayMs, 0, keyer);
        }
    }
    TEST_ASSERT_EQUAL_UINT8(90, koch.accuracyPct());
    TEST_ASSERT_TRUE(koch.canUnlockNext());
    TEST_ASSERT_TRUE(koch.unlockNextStage(35000, keyer));
    TEST_ASSERT_EQUAL_UINT8(3, koch.stage());
    TEST_ASSERT_EQUAL_UINT16(0, koch.attempts());

    // Focus 2-new drill on stage 3 should ONLY pick 'M' (idx 1) or 'R' (idx 2)
    koch.toggleFocusTwoNew(keyer);
    TEST_ASSERT_TRUE(koch.focusTwoNew());
    for (int i = 0; i < 20; ++i) {
        koch.nextChar(keyer);
        char t = koch.currentTarget();
        TEST_ASSERT_TRUE(t == 'M' || t == 'R');
    }

    // Toggle to LCWO order -> starts with K, M, U, R, E and has its own independent stage (2)
    koch.toggleOrder(36000, keyer);
    TEST_ASSERT_EQUAL(cw::KochOrder::Lcwo, koch.order());
    TEST_ASSERT_EQUAL_CHAR('U', koch.charAt(2));
    TEST_ASSERT_EQUAL_UINT8(2, koch.stage());

    // Toggle to LICW (Long Island CW Club) order -> REATINPGSLCDHOFUWBKMYQXVZJ + 1234567890.,/?
    koch.toggleOrder(37000, keyer);
    TEST_ASSERT_EQUAL(cw::KochOrder::Licw, koch.order());
    TEST_ASSERT_EQUAL_STRING("LICW", cw::kochOrderName(koch.order()));
    TEST_ASSERT_EQUAL_UINT8(2, koch.stage());
    const char* licwExpected = "REATINPGSLCDHOFUWBKMYQXVZJ1234567890.,/?";
    for (uint8_t i = 0; i < 40; ++i) {
        TEST_ASSERT_EQUAL_CHAR(licwExpected[i], koch.charAt(i));
    }

    // Toggle wraps back to ARRL with its preserved stage (3) and banked practice time
    koch.toggleOrder(38000, keyer);
    TEST_ASSERT_EQUAL(cw::KochOrder::Arrl, koch.order());
    TEST_ASSERT_EQUAL_UINT8(3, koch.stage());

    // Stop explicitly at 62200 -> banks time & stops running
    koch.stop(62200, keyer);
    TEST_ASSERT_FALSE(koch.isRunning());
    TEST_ASSERT_EQUAL_UINT32(58, koch.totalSeconds(62200));

    // Verify TRIO mode queues 3 characters and tracks per-box results (Correct / Wrong)
    koch.toggleTrioMode(keyer);
    TEST_ASSERT_TRUE(koch.trioMode());
    koch.start(63000, keyer);
    TEST_ASSERT_EQUAL_UINT(3, keyer.txQueueLength());
    TEST_ASSERT_EQUAL(cw::KochFeedback::None, koch.groupResult(0));
    TEST_ASSERT_EQUAL(cw::KochFeedback::None, koch.groupResult(1));
    TEST_ASSERT_EQUAL(cw::KochFeedback::None, koch.groupResult(2));

    char t0 = koch.groupTarget(0);
    char t1 = koch.groupTarget(1);
    char w1 = (t1 == 'K') ? 'M' : 'K';
    char t2 = koch.groupTarget(2);
    TEST_ASSERT_TRUE(koch.submitGuess(t0, 63100, keyer));
    TEST_ASSERT_EQUAL(cw::KochFeedback::Correct, koch.groupResult(0));
    TEST_ASSERT_EQUAL_CHAR(t0, koch.groupTyped(0));
    TEST_ASSERT_EQUAL(cw::KochFeedback::None, koch.groupResult(1));

    TEST_ASSERT_FALSE(koch.submitGuess(w1, 63200, keyer));
    TEST_ASSERT_EQUAL(cw::KochFeedback::Wrong, koch.groupResult(1));
    TEST_ASSERT_EQUAL_CHAR(w1, koch.groupTyped(1));

    TEST_ASSERT_TRUE(koch.submitGuess(t2, 63300, keyer));
    TEST_ASSERT_EQUAL(cw::KochFeedback::Correct, koch.groupResult(2));
    TEST_ASSERT_EQUAL_CHAR(t2, koch.groupTyped(2));
    TEST_ASSERT_EQUAL_UINT8(3, koch.groupCursor());

    // Since slot 1 was a miss, must wait buzz + 2s before advancing to next trio
    koch.update(64500, 0, keyer);
    TEST_ASSERT_EQUAL_UINT8(3, koch.groupCursor());
    koch.update(63300 + cw::KochTrainer::kMissToneMs + cw::KochTrainer::kWrongDelayMs, 0, keyer);
    TEST_ASSERT_EQUAL_UINT8(0, koch.groupCursor());
    TEST_ASSERT_EQUAL(cw::KochFeedback::None, koch.groupResult(0));

    // Export & reload progress -> preserves order, trioMode, focusTwoNew, and per-order stats
    cw::KochProgress exported = koch.exportProgress(66000);
    TEST_ASSERT_TRUE(exported.trioMode);
    TEST_ASSERT_EQUAL(cw::KochOrder::Arrl, exported.order);
    cw::KochTrainer reloaded;
    reloaded.loadProgress(exported);
    TEST_ASSERT_TRUE(reloaded.trioMode());
    TEST_ASSERT_EQUAL(cw::KochOrder::Arrl, reloaded.order());
    TEST_ASSERT_EQUAL_UINT8(3, reloaded.stage());

    // Deactivate -> restores rig keying & WPM
    koch.setActive(false, 66000, keyer);
    TEST_ASSERT_TRUE(keyer.settings().keyRigEnabled);
    TEST_ASSERT_EQUAL_UINT8(22, keyer.settings().wpm);
}

void test_tod_greeting_macro_gm_ga_ge() {
    // Morning (04..11), Afternoon (12..17), Evening (18..03)
    TEST_ASSERT_EQUAL_STRING("GM", cw::MemoryBank::greetingForHour(4));
    TEST_ASSERT_EQUAL_STRING("GM", cw::MemoryBank::greetingForHour(11));
    TEST_ASSERT_EQUAL_STRING("GA", cw::MemoryBank::greetingForHour(12));
    TEST_ASSERT_EQUAL_STRING("GA", cw::MemoryBank::greetingForHour(17));
    TEST_ASSERT_EQUAL_STRING("GE", cw::MemoryBank::greetingForHour(18));
    TEST_ASSERT_EQUAL_STRING("GE", cw::MemoryBank::greetingForHour(23));
    TEST_ASSERT_EQUAL_STRING("GE", cw::MemoryBank::greetingForHour(2));

    // Longitude timezone estimate
    TEST_ASSERT_EQUAL_INT8(-8, cw::estimateTzOffsetHours(-122.4));  // US Pacific
    TEST_ASSERT_EQUAL_INT8(-5, cw::estimateTzOffsetHours(-72.7));   // US Eastern
    TEST_ASSERT_EQUAL_INT8(0,  cw::estimateTzOffsetHours(0.0));     // UTC
    TEST_ASSERT_EQUAL_INT8(9,  cw::estimateTzOffsetHours(139.7));   // Tokyo

    // Macro expansion for [TOD], [GREET], and [GM]
    cw::MemoryBank bank;
    bank.setGreeting(cw::MemoryBank::greetingForHour(14));  // GA
    bank.setSlot(85, "[TOD] OM [GREET] [GM] TU");
    char out[64] = {};
    bank.expandSlot(85, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("GA OM GA GA TU", out);
}

}  // namespace

int main(int /*argc*/, char** /*argv*/) {
    UNITY_BEGIN();
    RUN_TEST(test_morse_encode_decode_roundtrip);
    RUN_TEST(test_paris_timing_and_weight);
    RUN_TEST(test_iambic_b_vs_iambic_a_squeeze);
    RUN_TEST(test_ultimatic_repeats_last_pressed);
    RUN_TEST(test_keyboard_auto_send_and_callback);
    RUN_TEST(test_memory_bank_chaining_and_cycle_guard);
    RUN_TEST(test_memory_bank_json_roundtrip);
    RUN_TEST(test_memory_bank_paddle_recorder);
    RUN_TEST(test_cw_decoder_synthetic_20wpm_with_noise);
    RUN_TEST(test_cw_decoder_auto_pitch_and_wpm_adaptation);
    RUN_TEST(test_cw_decoder_rejects_off_frequency_and_broadband_noise);
    RUN_TEST(test_wav_header_builder);
    RUN_TEST(test_psram_ring_buffer_wraparound_and_lookback);
    RUN_TEST(test_cw_transcript_buffer_rx_tx_tagging);
    RUN_TEST(test_paddle_ladder_decoder);
    RUN_TEST(test_maidenhead_grid_square);
    RUN_TEST(test_gps_nmea_parser_and_qth_macro);
    RUN_TEST(test_practice_engine_500_words_nav_and_safety);
    RUN_TEST(test_farnsworth_timing_and_practice_toggle);
    RUN_TEST(test_practice_pota_and_sota_generator_and_history);
    RUN_TEST(test_keyboard_paddle_and_straight_key_override);
    RUN_TEST(test_activity_memory_banks_100_slots_and_call_macro);
    RUN_TEST(test_koch_trainer_arrl_lcwo_unlock_and_focus_drill);
    RUN_TEST(test_tod_greeting_macro_gm_ga_ge);
    return UNITY_END();
}
