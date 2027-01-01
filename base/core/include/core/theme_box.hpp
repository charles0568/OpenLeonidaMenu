#pragma once

#include "ol/theme.hpp"
#include "ol/types.hpp"

namespace ol {

/* A theme of the player. What its files leave out is as in the default theme of the menu. */
struct OwnTheme {
    static constexpr int32_t nameSize = 64;

    char name[nameSize]; /* of its folder */
    Look look;
};

/*
 * The themes that the player put on the console. The loader fills in the list before the core starts, and later the
 * picture of the theme that the core asks for. Each field is written by one side only.
 */
struct ThemeBox {
    static constexpr int32_t most = 16;
    static constexpr uint32_t placeBits = 8;
    static constexpr uint32_t placeMask = (1U << placeBits) - 1;

    /* At the normal size of the menu, the picture has just these pixels. A lower header has fewer lines. */
    static constexpr int32_t headerWidth = 806;
    static constexpr int32_t mostHeaderLines = 218;
    static constexpr int32_t fullHeader = 190; /* the height that has all lines */

    static constexpr int32_t headerLines(int32_t height) {
        return clamp(height * mostHeaderLines / fullHeader, 1, mostHeaderLines);
    }
    static constexpr int32_t pixelSize = 3; /* red, green, blue */

    struct Answer {
        uint32_t hasHeader; /* or else the menu shows that of its first theme */
        int32_t headerLines;
        uint32_t wanted; /* what it was asked for, so that an old answer can be told from a new one */
    };

    int32_t count;
    OwnTheme themes[most];

    /* What the core asks for: the place of a theme + 1, and above it a number that changes, from placeBits on. */
    uint32_t wanted;

    Answer answer;
    uint8_t header[headerWidth * mostHeaderLines * pixelSize];
};

} // namespace ol
