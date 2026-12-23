#include "qso_words.h"
#include "config.h"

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

void PracticeEngine::shuffle(uint32_t seed) {
    if (seed == 0) seed = 0x12345678UL;
    uint32_t rng = seed;
    auto nextRand = [&]() -> uint32_t {
        rng = rng * 1664525UL + 1013904223UL;
        return rng;
    };

    for (size_t i = kQsoWordCount - 1; i > 0; --i) {
        size_t j = nextRand() % (i + 1);
        uint16_t tmp = order_[i];
        order_[i] = order_[j];
        order_[j] = tmp;
    }
    pos_ = 0;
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

const char* PracticeEngine::currentWord() const {
    return kQsoWords[order_[pos_]];
}

const char* PracticeEngine::prevWordText() const {
    size_t prevPos = (pos_ == 0) ? (kQsoWordCount - 1) : (pos_ - 1);
    return kQsoWords[order_[prevPos]];
}

void PracticeEngine::playCurrent(KeyerEngine& keyer) {
    if (!active_) return;
    applyKeyerTiming(keyer);

    keyer.clearTxQueue();
    keyer.enqueueText(currentWord());
    wasSending_ = true;
}

void PracticeEngine::nextWord(KeyerEngine& keyer) {
    pos_ = (pos_ + 1) % kQsoWordCount;
    playCurrent(keyer);
}

void PracticeEngine::prevWord(KeyerEngine& keyer) {
    pos_ = (pos_ == 0) ? (kQsoWordCount - 1) : (pos_ - 1);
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
