#pragma once

#include "ol/text.hpp"
#include "ol/types.hpp"

/* Whether there is a newer version of the menu. The loader asks for it, as the game may not. */

namespace ol {

/* What newestVersion() returns when it is no version. */
namespace newest {

inline constexpr int32_t notKnownYet = 0;
inline constexpr int32_t notReached = -1; /* no way to the server */
inline constexpr int32_t noAnswer = -2;   /* the server is there, but says nothing */
inline constexpr int32_t noVersion = -3;  /* what it says is no version */
inline constexpr int32_t notAsked = -4;   /* switched off, or a menu without an UPDATE_URL */

} // namespace newest

/* "1.40.2" as 1'040'002, so that a later version is a higher number. Blanks may follow, and the number
 * of a translated edition such as -zh1, which does not count. 0 for anything else. */
constexpr int32_t versionNumber(const char *text, size_t length) {
    constexpr int32_t partsNeeded = 3;
    constexpr int32_t most = 999;
    int32_t number = 0;
    size_t at = 0;
    for (int32_t i = 0; i < partsNeeded; i++) {
        int32_t part = 0;
        const size_t start = at;
        for (; at < length && text[at] >= '0' && text[at] <= '9'; at++) {
            part = (part * 10) + (text[at] - '0');
            if (part > most) {
                return 0;
            }
        }
        const bool isLast = i == partsNeeded - 1;
        if (at == start || (!isLast && (at >= length || text[at] != '.'))) {
            return 0;
        }
        at += isLast ? 0 : 1; /* the dot */
        number = (number * (most + 1)) + part;
    }
    if (at + 3 < length && text[at] == '-' && text[at + 1] == 'z' && text[at + 2] == 'h') {
        for (at += 3; at < length && text[at] >= '0' && text[at] <= '9'; at++) {
        }
    }
    for (; at < length; at++) {
        if (text[at] != ' ' && text[at] != '\n' && text[at] != '\r' && text[at] != '\t') {
            return 0;
        }
    }
    return number;
}

template <size_t size> constexpr int32_t versionNumber(const char (&text)[size]) {
    return versionNumber(text, size - 1);
}

/* False too for a menu whose own version is no number, such as 1.2.3-beta. */
constexpr bool isNewer(int32_t found, int32_t own) {
    return own != 0 && found > own;
}

inline TextWriter &appendVersion(TextWriter &out, int32_t number) {
    constexpr int32_t each = 1000;
    return out.append(number / each / each, '.', number / each % each, '.', number % each);
}

/* As a number, or one of `newest`. It is asked for while config.updateCheck is on. */
int32_t newestVersion();

/* Whether that one is newer than this menu. Not as long as it is not known, for whatever reason. */
bool hasNewerVersion();

} // namespace ol
