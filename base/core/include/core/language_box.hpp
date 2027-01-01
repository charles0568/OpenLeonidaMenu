#pragma once

#include "ol/types.hpp"

namespace ol {

/* What a language is written with. The game always has the letters of all European languages, and those of the others
 * only while it runs in one that needs them. */
enum class Letters : uint32_t { European, Chinese, Japanese, Korean };

/* Of a text in one of these languages. Only Japanese has kana. */
Letters lettersOf(const char *text);

struct LanguageName {
    static constexpr int32_t fileSize = 48;
    static constexpr int32_t nameSize = 64;

    char file[fileSize]; /* without .toml, which the settings keep */
    char name[nameSize]; /* what its speakers call it */
    Letters letters;
    uint32_t isAsInCode; /* nothing in it differs from the texts in the code */
};

/*
 * The languages to choose from: those of the menu, and those that the player put on the console. The loader fills in
 * the list before the core starts, and later the texts of the one that the core asks for. Each field is written by one
 * side only.
 */
struct LanguageBox {
    static constexpr int32_t most = 32;
    static constexpr uint32_t placeBits = 8;
    static constexpr uint32_t placeMask = (1U << placeBits) - 1;
    static constexpr size_t tableSize = 0x80000;

    int32_t count;
    LanguageName languages[most];

    /* What the core asks for: the place of a language + 1, and above it a number that changes, from placeBits on. */
    uint32_t wanted;

    struct Answer {
        uint32_t size; /* of the table, or 0 for the texts in the code */
        uint32_t wanted;
    };

    Answer answer;
    alignas(uint64_t) uint8_t table[tableSize]; /* see translation.hpp */
};

} // namespace ol
