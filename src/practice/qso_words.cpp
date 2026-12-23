#include "qso_words.h"
#include "config.h"
#include <stdio.h>
#include <string.h>

namespace cw {

namespace {

// 500 curated common CW QSO words, ham abbreviations, Q-codes, and everyday conversation words
constexpr const char* const kQsoWords[kQsoWordCount] = {
    // 1-50: Core CW QSO & Ham Abbreviations
    "CQ", "DE", "K", "KN", "BK", "SK", "AR", "BT", "RST", "599",
    "5NN", "QTH", "QSL", "QSO", "QRM", "QRN", "QSB", "QSY", "QRZ", "QRP",
    "QRO", "QRT", "QRX", "PSE", "TU", "TNX", "TKS", "UR", "FB", "OM",
    "YL", "XYL", "WX", "RIG", "ANT", "PWR", "HR", "ES", "FER", "AGN",
    "SRI", "HW", "CPI", "VY", "GL", "GD", "GE", "GM", "GN", "73",

    // 51-100: Station, Gear, Bands & Portable Ops
    "88", "POTA", "SOTA", "PARK", "SUMMIT", "CALL", "NAME", "OP", "AGE", "SHACK",
    "RADIO", "KEY", "KEYER", "PADDLE", "BUG", "WIRE", "DIPOLE", "EFHW", "LOOP", "YAGI",
    "VERT", "BEAM", "COAX", "TUNER", "SWR", "WATTS", "MILLIWATT", "BATTERY", "SOLAR", "GROUND",
    "FILTER", "NOISE", "STATIC", "FADING", "SIGNAL", "COPY", "SOLID", "WEAK", "STRONG", "LOUD",
    "CLEAR", "CLEAN", "TONE", "PITCH", "SPEED", "WPM", "BAND", "FREQ", "METER", "TEST",

    // 101-150: Bands, Modes, Weather & Geography
    "160M", "80M", "40M", "30M", "20M", "17M", "15M", "12M", "10M", "6M",
    "2M", "HF", "VHF", "UHF", "CW", "SSB", "AM", "FM", "DX", "LOCAL",
    "SUNNY", "CLOUDY", "RAIN", "SNOW", "WIND", "WINDY", "WARM", "COOL", "COLD", "HOT",
    "TEMP", "DEG", "FOG", "STORM", "DRY", "WET", "HUMID", "BREEZE", "SKY", "BLUE",
    "NORTH", "SOUTH", "EAST", "WEST", "NEAR", "CITY", "TOWN", "STATE", "COUNTY", "GRID",

    // 151-200: Portable, Nature & QTH Words
    "COAST", "BEACH", "HILL", "HILLS", "MOUNTAIN", "VALLEY", "ISLAND", "LAKE", "RIVER", "CREEK",
    "FOREST", "WOODS", "TRAIL", "CAMP", "TENT", "FIELD", "BENCH", "TABLE", "TREE", "TREES",
    "PINE", "OAK", "ROCK", "PEAK", "RIDGE", "PASS", "ROAD", "HIGHWAY", "MILES", "FEET",
    "HOME", "HOUSE", "YARD", "ROOF", "ATTIC", "DESK", "CHAIR", "MOBILE", "PORTABLE", "FIXED",
    "CAR", "TRUCK", "VAN", "BIKE", "BOAT", "SHIP", "PLANE", "TOWER", "MAST", "POLE",

    // 201-250: Top Everyday QSO Pronouns, Verbs & Connectors
    "THE", "AND", "FOR", "YOU", "YOUR", "ARE", "WITH", "THAT", "THIS", "FROM",
    "HAVE", "HAS", "HAD", "WAS", "WERE", "WILL", "WOULD", "COULD", "SHOULD", "CAN",
    "NOT", "BUT", "ALL", "OUT", "NOW", "NEW", "OLD", "ONE", "TWO", "THREE",
    "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE", "ZERO", "TEN", "HUNDRED", "THOUSAND",
    "HERE", "THERE", "WHERE", "WHEN", "WHAT", "WHO", "HOW", "WHY", "WHICH", "WELL",

    // 251-300: Common QSO Conversation Words
    "GOOD", "GREAT", "FINE", "NICE", "BEST", "BETTER", "VERY", "MUCH", "MANY", "MORE",
    "MOST", "SOME", "ANY", "EVERY", "OTHER", "ANOTHER", "SAME", "DIFFERENT", "FIRST", "LAST",
    "NEXT", "BACK", "AGAIN", "SOON", "LATER", "TODAY", "TONIGHT", "MORNING", "EVENING", "NIGHT",
    "DAY", "WEEK", "MONTH", "YEAR", "TIME", "HOUR", "MIN", "SEC", "LONG", "SHORT",
    "HIGH", "LOW", "BIG", "SMALL", "LITTLE", "LARGE", "FAST", "SLOW", "EASY", "HARD",

    // 301-350: Common Action Verbs in CW QSOs
    "WORK", "WORKED", "WORKING", "HEAR", "HEARD", "HEARING", "LISTEN", "SEND", "SENT", "SENDING",
    "CALL", "CALLED", "CALLING", "ANSWER", "REPLY", "THANK", "THANKS", "HOPE", "WISH", "LIKE",
    "LOVE", "ENJOY", "FUN", "PLAY", "TRY", "TRIED", "TRYING", "MAKE", "MADE", "BUILD",
    "BUILT", "USE", "USED", "USING", "RUN", "RUNNING", "GET", "GOT", "GIVE", "GAVE",
    "TAKE", "TOOK", "COME", "CAME", "GO", "GOING", "WENT", "SEE", "SAW", "KNOW",

    // 351-400: More QSO Conversation & Technical Terms
    "THINK", "FEEL", "FIND", "FOUND", "KEEP", "KEPT", "START", "STOP", "WAIT", "HOLD",
    "CHECK", "LOG", "LOGGED", "CARD", "LOTW", "EQSL", "BUREAU", "DIRECT", "MAIL", "EMAIL",
    "WEB", "CLUB", "NET", "CONTEST", "AWARD", "WAB", "WAS", "DXCC", "IOTA", "ACTIVATOR",
    "HUNTER", "CHASER", "SPOT", "SPOTTED", "CLUSTER", "SKIMMER", "RBN", "BEACON", "PROP", "CONDITIONS",
    "OPEN", "CLOSED", "QUIET", "BUSY", "CROWDED", "UP", "DOWN", "SPLIT", "ZERO", "BEAT",

    // 401-450: Electronics, Kits & Amateur Radio Hobby
    "KIT", "HOMEBREW", "TRANSCEIVER", "RECEIVER", "TRANSMITTER", "AMP", "LINEAR", "PREAMP", "ATTEN", "AGC",
    "RIT", "XIT", "VFO", "MEMORY", "SCAN", "MENU", "DISPLAY", "SCREEN", "KNOB", "DIAL",
    "SWITCH", "BUTTON", "JACK", "PLUG", "CABLE", "CONNECTOR", "ADAPTER", "BALUN", "UNUN", "CHOKE",
    "TRAP", "COIL", "CAPACITOR", "RESISTOR", "DIODE", "TRANSISTOR", "RELAY", "BOARD", "CASE", "BOX",
    "SOLDER", "BENCH", "SCOPE", "ANALYZER", "DUMMY", "LOAD", "VOLTS", "AMPS", "OHMS", "HERTZ",

    // 451-500: Friendly Ragchew & Closing Words
    "FRIEND", "FRIENDS", "FAMILY", "WIFE", "HUSBAND", "KIDS", "DOG", "CAT", "COFFEE", "TEA",
    "DINNER", "LUNCH", "BREAKFAST", "RETIRED", "JOB", "ENGINEER", "TEACHER", "PILOT", "DOCTOR", "STUDENT",
    "LICENSE", "TICKET", "EXTRA", "GENERAL", "TECH", "NOVICE", "YEARS", "SINCE", "FIRST", "ALWAYS",
    "OFTEN", "NEVER", "SOMETIMES", "MAYBE", "SURE", "YES", "NO", "OK", "ROGER", "WILCO",
    "STAND", "BY", "OVER", "OUT", "CHEERS", "GREETINGS", "REGARDS", "LUCK", "SAFE", "TRAVELS"
};

static_assert(sizeof(kQsoWords) / sizeof(kQsoWords[0]) == kQsoWordCount, "Expected exactly 500 QSO words");

constexpr const char* const kCallPrefixes[] = {
    "K", "W", "N", "AA", "AB", "AC", "KD", "KE", "KF", "KG", "KI", "KJ", "KK", "KM", "KN", "WA", "WB", "VE"
};
constexpr const char* const kUsStates[] = {
    "CA", "OR", "WA", "NV", "AZ", "UT", "CO", "ID", "MT", "WY",
    "NM", "TX", "MN", "WI", "MI", "OH", "PA", "NY", "VA", "NC",
    "SC", "GA", "FL", "TN", "ME", "VT", "NH", "MA", "CT"
};
constexpr const char* const kRstReports[] = {
    "599", "5NN", "579", "559", "589", "569", "449", "549"
};
constexpr const char* const kSotaRegions[] = {
    "W6/NC", "W6/SC", "W6/CT", "W6/NS", "W6/CC",
    "W7W/KG", "W7W/LC", "W7W/PL", "W7O/WV", "W7O/NC",
    "W7A/MN", "W7U/SL", "W0C/FR", "W0C/SR", "W4C/CM",
    "W4V/SH", "W2/GC", "W1/HA", "VE7/LM"
};
constexpr const char* const kArrlSections[] = {
    "SCV", "EB", "SF", "SJV", "LAX", "ORG", "SDG", "SV", "SB",
    "OR", "WWA", "EWA", "ID", "MT", "NV", "UT", "AZ", "CO", "NM",
    "STX", "NTX", "WTX", "MN", "WI", "IL", "MI", "OH", "PA", "NY",
    "NNJ", "ENY", "WMA", "EMA", "CT", "NH", "VA", "NC", "GA", "NFL", "BC", "ON"
};
constexpr const char* const kFieldDayClasses[] = {
    "1A", "2A", "3A", "4A", "5A", "1B", "2B", "1C", "1D", "1E", "2E", "2F"
};
constexpr const char* const kOpNames[] = {
    "MIKE", "BOB", "JIM", "DAVE", "DAN", "TOM", "KEN", "BILL", "JOHN", "PAUL",
    "STEVE", "MARK", "RICH", "GARY", "DON", "RON", "JEFF", "GREG", "AL", "ED",
    "RAY", "PETE", "RICK", "BRAD", "KEVIN", "ALAN", "FRED", "TIM", "SUE", "ANN"
};
constexpr const char* const kRigs[] = {
    "KX2", "KX3", "IC705", "IC7300", "FT891", "FTDX10", "QMX", "K3", "K4", "TS590", "TR35"
};
constexpr const char* const kAntennas[] = {
    "EFHW", "DIPOLE", "VERT", "YAGI", "LOOP", "INV V", "RANDOM WIRE", "WHIP"
};
constexpr const char* const kWxWords[] = {
    "SUNNY", "CLEAR", "CLOUDY", "WINDY", "COOL", "WARM", "RAIN", "FOGGY"
};
struct DxPrefix {
    const char* pfx;
    uint8_t     zone;
};
constexpr DxPrefix kDxPrefixes[] = {
    {"JA", 25}, {"JH", 25}, {"JR", 25}, {"DL", 14}, {"DK", 14},
    {"G",  14}, {"M",  14}, {"F",  14}, {"I",  15}, {"OE", 15},
    {"SM", 14}, {"OH", 15}, {"VK", 30}, {"ZL", 32}, {"KH6", 31},
    {"KL7", 1}, {"VE7", 3}, {"VE3", 4}, {"PY", 11}, {"LU", 13}, {"XE", 6}
};

}  // namespace

const char* getQsoWord(size_t index) {
    if (index >= kQsoWordCount) return "";
    return kQsoWords[index];
}

PracticeEngine::PracticeEngine() {
    for (size_t i = 0; i < kQsoWordCount; ++i) {
        order_[i] = static_cast<uint16_t>(i);
    }
    shuffle(0x6C4D55A1UL);
}

uint32_t PracticeEngine::nextRand() {
    rng_ = rng_ * 1664525UL + 1013904223UL;
    return rng_;
}

void PracticeEngine::generateCallsign(char* outBuf, size_t outSize) {
    const char* pfx = kCallPrefixes[nextRand() % (sizeof(kCallPrefixes) / sizeof(kCallPrefixes[0]))];
    char digit = static_cast<char>('0' + (nextRand() % 10));
    size_t suffixLen = (strlen(pfx) == 1) ? (2 + (nextRand() % 2)) : (2 + (nextRand() % 2));
    if (strlen(pfx) == 2 && pfx[0] == 'A' && suffixLen > 2) suffixLen = 2;

    char suf[4] = {};
    for (size_t i = 0; i < suffixLen; ++i) {
        suf[i] = static_cast<char>('A' + (nextRand() % 26));
    }
    snprintf(outBuf, outSize, "%s%c%s", pfx, digit, suf);
}

void PracticeEngine::generateDxCallsign(char* outBuf, size_t outSize, unsigned& outZone) {
    const auto& dx = kDxPrefixes[nextRand() % (sizeof(kDxPrefixes) / sizeof(kDxPrefixes[0]))];
    outZone = dx.zone;
    size_t pLen = strlen(dx.pfx);
    bool hasDigit = (pLen > 0 && dx.pfx[pLen - 1] >= '0' && dx.pfx[pLen - 1] <= '9');
    char digit = static_cast<char>('0' + (nextRand() % 10));
    size_t sufLen = 2 + (nextRand() % 2);
    char suf[4] = {};
    for (size_t i = 0; i < sufLen; ++i) {
        suf[i] = static_cast<char>('A' + (nextRand() % 26));
    }
    if (hasDigit) {
        snprintf(outBuf, outSize, "%s%s", dx.pfx, suf);
    } else {
        snprintf(outBuf, outSize, "%s%c%s", dx.pfx, digit, suf);
    }
}

void PracticeEngine::generateTransaction(PracticeMode m, char* outBuf, size_t outSize) {
    char call[12];
    generateCallsign(call, sizeof(call));
    const char* rst   = kRstReports[nextRand() % (sizeof(kRstReports) / sizeof(kRstReports[0]))];
    const char* state = kUsStates[nextRand() % (sizeof(kUsStates) / sizeof(kUsStates[0]))];

    switch (m) {
        case PracticeMode::Pota: {
            unsigned parkNum = 1000 + static_cast<unsigned>(nextRand() % 8999);
            switch (nextRand() % 6) {
                case 0: snprintf(outBuf, outSize, "CQ POTA CQ POTA DE %s K", call); break;
                case 1: snprintf(outBuf, outSize, "%s UR %s %s US-%04u BK", kStationCallsign, rst, state, parkNum); break;
                case 2: snprintf(outBuf, outSize, "TU UR %s %s %s PARK US-%04u K", rst, rst, state, parkNum); break;
                case 3: snprintf(outBuf, outSize, "R TU %s %s %s 73 DE %s", rst, rst, state, call); break;
                case 4: snprintf(outBuf, outSize, "P2P UR %s %s US-%04u BK", rst, state, parkNum); break;
                default: snprintf(outBuf, outSize, "TU 73 CQ POTA DE %s K", call); break;
            }
            break;
        }
        case PracticeMode::Sota: {
            const char* reg = kSotaRegions[nextRand() % (sizeof(kSotaRegions) / sizeof(kSotaRegions[0]))];
            unsigned sumNum = 1 + static_cast<unsigned>(nextRand() % 249);
            switch (nextRand() % 6) {
                case 0: snprintf(outBuf, outSize, "CQ SOTA CQ SOTA DE %s K", call); break;
                case 1: snprintf(outBuf, outSize, "%s UR %s %s %s-%03u BK", kStationCallsign, rst, rst, reg, sumNum); break;
                case 2: snprintf(outBuf, outSize, "S2S UR %s %s-%03u K", rst, reg, sumNum); break;
                case 3: snprintf(outBuf, outSize, "R TU %s %s %s 73 DE %s", rst, rst, state, call); break;
                case 4: snprintf(outBuf, outSize, "TU FER S2S %s %s-%03u 73 EE", rst, reg, sumNum); break;
                default: snprintf(outBuf, outSize, "RR TU 73 CQ SOTA DE %s K", call); break;
            }
            break;
        }
        case PracticeMode::FieldDay: {
            const char* cls = kFieldDayClasses[nextRand() % (sizeof(kFieldDayClasses) / sizeof(kFieldDayClasses[0]))];
            const char* sec = kArrlSections[nextRand() % (sizeof(kArrlSections) / sizeof(kArrlSections[0]))];
            switch (nextRand() % 5) {
                case 0: snprintf(outBuf, outSize, "CQ FD CQ FD DE %s %s K", call, call); break;
                case 1: snprintf(outBuf, outSize, "%s %s %s %s %s BK", kStationCallsign, cls, sec, cls, sec); break;
                case 2: snprintf(outBuf, outSize, "R TU %s %s GL 73", cls, sec); break;
                case 3: snprintf(outBuf, outSize, "TU %s %s DE %s K", cls, sec, call); break;
                default: snprintf(outBuf, outSize, "NR %s %s PSE COPY BK", cls, sec); break;
            }
            break;
        }
        case PracticeMode::Cwt: {
            const char* name = kOpNames[nextRand() % (sizeof(kOpNames) / sizeof(kOpNames[0]))];
            unsigned num = 100 + static_cast<unsigned>(nextRand() % 3800);
            switch (nextRand() % 5) {
                case 0: snprintf(outBuf, outSize, "CQ CWT DE %s", call); break;
                case 1: snprintf(outBuf, outSize, "%s %s %u", kStationCallsign, name, num); break;
                case 2: snprintf(outBuf, outSize, "TU %s %u", name, num); break;
                case 3: snprintf(outBuf, outSize, "%s %s %s", kStationCallsign, name, state); break;
                default: snprintf(outBuf, outSize, "TU %s %s CQ CWT DE %s", name, state, call); break;
            }
            break;
        }
        case PracticeMode::Sweepstakes: {
            static const char kPrec[] = {'Q', 'A', 'B', 'U', 'M', 'S'};
            unsigned serial = 1 + static_cast<unsigned>(nextRand() % 950);
            char prec = kPrec[nextRand() % sizeof(kPrec)];
            unsigned chk = static_cast<unsigned>(nextRand() % 100);
            const char* sec = kArrlSections[nextRand() % (sizeof(kArrlSections) / sizeof(kArrlSections[0]))];
            switch (nextRand() % 3) {
                case 0: snprintf(outBuf, outSize, "CQ SS DE %s %s K", call, call); break;
                case 1: snprintf(outBuf, outSize, "NR %u %c %s %02u %s BK", serial, prec, call, chk, sec); break;
                default: snprintf(outBuf, outSize, "%s %u %c %s %02u %s", kStationCallsign, serial, prec, call, chk, sec); break;
            }
            break;
        }
        case PracticeMode::DxContest: {
            char dxCall[12];
            unsigned zone = 14;
            generateDxCallsign(dxCall, sizeof(dxCall), zone);
            // Mix standard and cut-number zones (e.g., 5NN 03 / 5NN T3 / 5NN 14 / 5NN 25)
            char zStr[6];
            if (zone < 10 && (nextRand() % 2 == 0)) {
                snprintf(zStr, sizeof(zStr), "T%u", zone);
            } else {
                snprintf(zStr, sizeof(zStr), "%02u", zone);
            }
            switch (nextRand() % 4) {
                case 0: snprintf(outBuf, outSize, "CQ TEST DE %s %s", dxCall, dxCall); break;
                case 1: snprintf(outBuf, outSize, "%s 5NN %s %s", kStationCallsign, zStr, zStr); break;
                case 2: snprintf(outBuf, outSize, "TU 5NN %s DE %s", zStr, dxCall); break;
                default: snprintf(outBuf, outSize, "5NN %s BK", zStr); break;
            }
            break;
        }
        case PracticeMode::Callsigns: {
            char cBuf[12];
            unsigned z = 0;
            if (nextRand() % 3 == 0) {
                generateDxCallsign(cBuf, sizeof(cBuf), z);
            } else {
                generateCallsign(cBuf, sizeof(cBuf));
            }
            uint32_t sufRoll = nextRand() % 8;
            if (sufRoll == 0)      snprintf(outBuf, outSize, "%s/P", cBuf);
            else if (sufRoll == 1) snprintf(outBuf, outSize, "%s/M", cBuf);
            else if (sufRoll == 2) snprintf(outBuf, outSize, "%s/7", cBuf);
            else                   snprintf(outBuf, outSize, "%s", cBuf);
            break;
        }
        case PracticeMode::Ragchew:
        default: {
            const char* name = kOpNames[nextRand() % (sizeof(kOpNames) / sizeof(kOpNames[0]))];
            const char* rig  = kRigs[nextRand() % (sizeof(kRigs) / sizeof(kRigs[0]))];
            const char* ant  = kAntennas[nextRand() % (sizeof(kAntennas) / sizeof(kAntennas[0]))];
            const char* wx   = kWxWords[nextRand() % (sizeof(kWxWords) / sizeof(kWxWords[0]))];
            unsigned pwr  = (nextRand() % 3 == 0) ? 5 : ((nextRand() % 2 == 0) ? 10 : 100);
            unsigned temp = 42 + static_cast<unsigned>(nextRand() % 45);
            unsigned skcc = 1000 + static_cast<unsigned>(nextRand() % 26000);
            switch (nextRand() % 5) {
                case 0: snprintf(outBuf, outSize, "RIG %s %uW ANT %s BK", rig, pwr, ant); break;
                case 1: snprintf(outBuf, outSize, "WX %s %uF HR IN %s", wx, temp, state); break;
                case 2: snprintf(outBuf, outSize, "NAME %s UR %s IN %s HW CPI?", name, rst, state); break;
                case 3: snprintf(outBuf, outSize, "SKCC %uT NAME %s %s BK", skcc, name, state); break;
                default: snprintf(outBuf, outSize, "TNX FER NICE QSO %s 73 DE %s", name, call); break;
            }
            break;
        }
    }
}

void PracticeEngine::resetTxHistory() {
    txCount_  = 1;
    txCursor_ = 0;
    txSeqNum_ = 1;
    generateTransaction(mode_, txHist_[0], kMaxTxTextLen);
}

void PracticeEngine::shuffle(uint32_t seed) {
    rng_ = (seed != 0) ? seed : 0x12345678UL;

    for (size_t i = kQsoWordCount - 1; i > 0; --i) {
        size_t j = nextRand() % (i + 1);
        uint16_t tmp = order_[i];
        order_[i] = order_[j];
        order_[j] = tmp;
    }
    pos_ = 0;

    if (mode_ != PracticeMode::Words) {
        resetTxHistory();
    }
}

void PracticeEngine::setMode(PracticeMode mode, KeyerEngine& keyer) {
    if (mode_ == mode) return;
    mode_ = mode;
    keyer.clearTxQueue();
    wasSending_ = false;
    if (mode_ != PracticeMode::Words) {
        resetTxHistory();
    }
}

void PracticeEngine::cycleMode(KeyerEngine& keyer) {
    uint8_t next = (static_cast<uint8_t>(mode_) + 1) % static_cast<uint8_t>(PracticeMode::Count);
    setMode(static_cast<PracticeMode>(next), keyer);
}

uint8_t PracticeEngine::effectiveCharWpm() const {
    if (!farnsworth_) return practiceWpm_;
    // Standard ARRL Farnsworth: crisp 20 WPM characters below 20 WPM,
    // or +5 WPM faster (up to 30 WPM) when practicing at 20+ WPM.
    if (practiceWpm_ < 20) return 20;
    uint8_t c = practiceWpm_ + 5;
    return (c > 30) ? 30 : c;
}

void PracticeEngine::applyKeyerTiming(KeyerEngine& keyer) {
    KeyerSettings ks = keyer.settings();
    ks.keyRigEnabled = false;  // Safety guarantee: never key the rig in Practice mode
    if (farnsworth_) {
        ks.wpm           = effectiveCharWpm();
        ks.farnsworthWpm = practiceWpm_;
    } else {
        ks.wpm           = practiceWpm_;
        ks.farnsworthWpm = 0;
    }
    keyer.setSettings(ks);
}

void PracticeEngine::setActive(bool active, KeyerEngine& keyer) {
    if (active_ == active) return;

    if (active) {
        // Save normal operating WPM and rig-keying state; force rig keying OFF for safety
        KeyerSettings ks = keyer.settings();
        savedKeyerWpm_      = ks.wpm;
        savedRigKeyEnabled_ = ks.keyRigEnabled;
        practiceWpm_        = ks.wpm;

        keyer.stopAll();
        active_      = true;
        autoPlaying_ = false;
        wasSending_  = false;
        applyKeyerTiming(keyer);
    } else {
        // Stop any practice playback and restore normal station WPM, Farnsworth OFF & rig-keying state
        keyer.stopAll();
        KeyerSettings ks = keyer.settings();
        ks.wpm           = savedKeyerWpm_;
        ks.farnsworthWpm = 0;
        ks.keyRigEnabled = savedRigKeyEnabled_;
        keyer.setSettings(ks);

        active_      = false;
        autoPlaying_ = false;
        wasSending_  = false;
    }
}

void PracticeEngine::setWpm(uint8_t wpm, KeyerEngine& keyer) {
    if (wpm < kMinWpm) wpm = kMinWpm;
    if (wpm > 50) wpm = 50;
    practiceWpm_ = wpm;
    if (active_) {
        applyKeyerTiming(keyer);
    }
}

void PracticeEngine::setFarnsworth(bool enabled, KeyerEngine& keyer) {
    farnsworth_ = enabled;
    if (active_) {
        applyKeyerTiming(keyer);
    }
}

size_t PracticeEngine::currentPosition() const {
    if (mode_ == PracticeMode::Words) return pos_;
    return (txSeqNum_ > 0) ? (txSeqNum_ - 1) : 0;
}

size_t PracticeEngine::totalItems() const {
    return (mode_ == PracticeMode::Words) ? kQsoWordCount : 0;
}

const char* PracticeEngine::currentWord() const {
    if (mode_ == PracticeMode::Words) {
        return kQsoWords[order_[pos_]];
    }
    return (txCount_ > 0) ? txHist_[txCursor_] : "";
}

const char* PracticeEngine::prevWordText() const {
    if (mode_ == PracticeMode::Words) {
        size_t prevPos = (pos_ == 0) ? (kQsoWordCount - 1) : (pos_ - 1);
        return kQsoWords[order_[prevPos]];
    }
    if (txCursor_ > 0) {
        return txHist_[txCursor_ - 1];
    }
    return "---";
}

void PracticeEngine::playCurrent(KeyerEngine& keyer) {
    if (!active_) return;
    applyKeyerTiming(keyer);

    keyer.clearTxQueue();
    keyer.enqueueText(currentWord());
    wasSending_ = true;
}

void PracticeEngine::nextWord(KeyerEngine& keyer) {
    if (mode_ == PracticeMode::Words) {
        pos_ = (pos_ + 1) % kQsoWordCount;
    } else {
        if (txCursor_ + 1 < txCount_) {
            txCursor_++;
            txSeqNum_++;
        } else {
            // Generate a new POTA/SOTA transaction; shift history if full
            if (txCount_ < kTxHistorySize) {
                txCursor_ = txCount_;
                txCount_++;
            } else {
                for (size_t i = 1; i < kTxHistorySize; ++i) {
                    memcpy(txHist_[i - 1], txHist_[i], kMaxTxTextLen);
                }
                txCursor_ = kTxHistorySize - 1;
            }
            txSeqNum_++;
            generateTransaction(mode_, txHist_[txCursor_], kMaxTxTextLen);
        }
    }
    playCurrent(keyer);
}

void PracticeEngine::prevWord(KeyerEngine& keyer) {
    if (mode_ == PracticeMode::Words) {
        pos_ = (pos_ == 0) ? (kQsoWordCount - 1) : (pos_ - 1);
    } else if (txCursor_ > 0) {
        txCursor_--;
        if (txSeqNum_ > 1) txSeqNum_--;
    }
    playCurrent(keyer);
}

void PracticeEngine::toggleAutoPlay(KeyerEngine& keyer) {
    if (!active_) return;
    autoPlaying_ = !autoPlaying_;
    if (autoPlaying_) {
        autoAdvance_ = true;
        playCurrent(keyer);
    } else {
        keyer.clearTxQueue();
    }
}

void PracticeEngine::stop(KeyerEngine& keyer) {
    autoPlaying_ = false;
    wasSending_  = false;
    keyer.clearTxQueue();
}

void PracticeEngine::update(uint32_t nowMs, uint32_t nowUs, KeyerEngine& keyer) {
    if (!active_ || !autoAdvance_ || !autoPlaying_) return;

    bool sending = keyer.isSendingAutoText() || keyer.isTransmitting(nowUs);
    if (sending) {
        wasSending_ = true;
        return;
    }

    if (wasSending_) {
        wasSending_ = false;
        lastDoneMs_ = nowMs;
        return;
    }

    if (static_cast<uint32_t>(nowMs - lastDoneMs_) >= wordGapMs_) {
        nextWord(keyer);
    }
}

}  // namespace cw
