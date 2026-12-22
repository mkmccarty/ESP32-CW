#pragma once

#include <stdint.h>
#include <stddef.h>

namespace cw {

// Encodes an ASCII character (case-insensitive) to a Morse string of '.' and '-'.
// Returns nullptr if the character is unsupported (or space, which is handled as word gap).
const char* encodeCharToMorse(char c);

// Decodes a Morse element string (e.g., ".-", "-...") to an ASCII character.
// Returns '?' if unrecognized, or 0 if pattern is empty.
char decodeMorseToChar(const char* pattern);

// Decodes a Morse pattern to a human-readable string (supports prosigns like "<AR>", "<SK>", "<KN>").
// Returns nullptr if unrecognized.
const char* decodeMorseToString(const char* pattern);

}  // namespace cw
