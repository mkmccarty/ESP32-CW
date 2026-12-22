#include "morse_table.h"
#include <ctype.h>
#include <string.h>

namespace cw {

namespace {

struct MorseEntry {
    char        ch;
    const char* pattern;
};

constexpr MorseEntry kMorseTable[] = {
    // Letters A-Z
    {'A', ".-"},
    {'B', "-..."},
    {'C', "-.-."},
    {'D', "-.."},
    {'E', "."},
    {'F', "..-."},
    {'G', "--."},
    {'H', "...."},
    {'I', ".."},
    {'J', ".---"},
    {'K', "-.-"},
    {'L', ".-.."},
    {'M', "--"},
    {'N', "-."},
    {'O', "---"},
    {'P', ".--."},
    {'Q', "--.-"},
    {'R', ".-."},
    {'S', "..."},
    {'T', "-"},
    {'U', "..-"},
    {'V', "...-"},
    {'W', ".--"},
    {'X', "-..-"},
    {'Y', "-.--"},
    {'Z', "--.."},

    // Digits 0-9
    {'0', "-----"},
    {'1', ".----"},
    {'2', "..---"},
    {'3', "...--"},
    {'4', "....-"},
    {'5', "....."},
    {'6', "-...."},
    {'7', "--..."},
    {'8', "---.."},
    {'9', "----."},

    // Punctuation & Ham Symbols
    {'.', ".-.-.-"},
    {',', "--..--"},
    {'?', "..--.."},
    {'/', "-..-."},
    {'=', "-...-"},   // <BT>
    {'+', ".-.-."},   // <AR>
    {'-', "-....-"},
    {'@', ".--.-."},
    {'\'', ".----."},
    {'"', ".-..-."},
    {'(', "-.--."},   // <KN>
    {')', "-.--.-"},
    {':', "---..."},
    {';', "-.-.-."},
    {'!', "-.-.--"},
    {'&', ".-..."},   // <AS>
};

struct ProsignEntry {
    const char* label;
    const char* pattern;
};

constexpr ProsignEntry kProsignTable[] = {
    {"<AR>", ".-.-."},
    {"<AS>", ".-..."},
    {"<BK>", "-...-.-"},
    {"<BT>", "-...-"},
    {"<KN>", "-.--."},
    {"<SK>", "...-.-"},
    {"<VE>", "...-."},
};

}  // namespace

const char* encodeCharToMorse(char c) {
    char upper = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    for (const auto& entry : kMorseTable) {
        if (entry.ch == upper) {
            return entry.pattern;
        }
    }
    return nullptr;
}

char decodeMorseToChar(const char* pattern) {
    if (!pattern || pattern[0] == '\0') {
        return 0;
    }
    for (const auto& entry : kMorseTable) {
        if (strcmp(entry.pattern, pattern) == 0) {
            return entry.ch;
        }
    }
    return '?';
}

const char* decodeMorseToString(const char* pattern) {
    if (!pattern || pattern[0] == '\0') {
        return nullptr;
    }
    // Check single characters first
    static char singleBuf[2] = {0, 0};
    for (const auto& entry : kMorseTable) {
        if (strcmp(entry.pattern, pattern) == 0) {
            singleBuf[0] = entry.ch;
            return singleBuf;
        }
    }
    // Check multi-char ham prosigns
    for (const auto& ps : kProsignTable) {
        if (strcmp(ps.pattern, pattern) == 0) {
            return ps.label;
        }
    }
    return nullptr;
}

}  // namespace cw
