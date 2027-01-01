#include "ol_loader/tag_text.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>
#include <string_view>

namespace ol::loader {

namespace {

using Bytes = std::span<const uint8_t>;
using Letters = std::u32string;

/* --- From bytes to letters ------------------------------------------------------------------- */

constexpr bool isFirstHalf(char32_t unit) {
    return unit >= 0xd800 && unit < 0xdc00;
}

constexpr bool isSecondHalf(char32_t unit) {
    return unit >= 0xdc00 && unit < 0xe000;
}

/* How many bytes of a letter come after its first one, for a letter with several. */
constexpr size_t bytesAfter(uint8_t first) {
    if (first >= 0xf0) {
        return 3;
    }
    return first >= 0xe0 ? 2 : 1;
}

/* Nothing when it is not UTF-8. The last letter may be cut off, and is left out then, but only after another one that
 * is surely UTF-8: "Caf\xe9" is not. */
std::optional<Letters> fromUtf8(Bytes bytes) {
    constexpr std::array<char32_t, 4> lowest = {0, 0x80, 0x800, 0x10000}; /* for so many bytes after the first */
    constexpr char32_t highest = 0x10ffff;
    Letters letters;
    bool isCertain = false;
    for (size_t i = 0; i < bytes.size();) {
        const uint8_t first = bytes[i++];
        if (first < 0x80) {
            letters += first;
            continue;
        }
        if (first < 0xc0 || first >= 0xf8) {
            return std::nullopt;
        }
        const size_t more = bytesAfter(first);
        char32_t letter = first & (0x3fU >> more);
        for (size_t k = 0; k < more; k++, i++) {
            if (i == bytes.size()) {
                return isCertain ? std::optional(letters) : std::nullopt;
            }
            if ((bytes[i] & 0xc0U) != 0x80) {
                return std::nullopt;
            }
            letter = (letter << 6U) | (bytes[i] & 0x3fU);
        }
        if (letter < lowest[more] || letter > highest || isFirstHalf(letter) || isSecondHalf(letter)) {
            return std::nullopt;
        }
        letters += letter;
        isCertain = true;
    }
    return letters;
}

/* The code page 1252, which is Latin-1 with some more letters in place of control characters. */
Letters fromWindows(Bytes bytes) {
    constexpr uint8_t firstMore = 0x80;
    constexpr char16_t more[] = {
        0x20ac, 0,      0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160,
        0x2039, 0x0152, 0,      0x017d, 0,      0,      0x2018, 0x2019, 0x201c, 0x201d, 0x2022,
        0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0,      0x017e, 0x0178,
    };
    Letters letters;
    for (const uint8_t byte : bytes) {
        const bool isMore = byte >= firstMore && byte < firstMore + std::size(more);
        letters += isMore ? char32_t{more[byte - firstMore]} : char32_t{byte};
    }
    return letters;
}

/* A half of a pair without the other one is left out. */
Letters fromUtf16(Bytes bytes, bool isHighFirst) {
    constexpr char32_t mark = 0xfeff;
    constexpr char32_t turnedMark = 0xfffe;
    const auto unitAt = [bytes](size_t place, bool isHighFirst) {
        const char32_t first = bytes[place];
        const char32_t second = bytes[place + 1];
        return isHighFirst ? (first << 8U) | second : (second << 8U) | first;
    };
    size_t place = 0;
    if (bytes.size() >= 2) {
        const char32_t start = unitAt(0, isHighFirst);
        isHighFirst = start == turnedMark ? !isHighFirst : isHighFirst;
        place = start == mark || start == turnedMark ? 2 : 0;
    }
    Letters letters;
    char32_t firstHalf = 0;
    for (; place + 1 < bytes.size(); place += 2) {
        const char32_t unit = unitAt(place, isHighFirst);
        if (unit == 0) {
            break;
        }
        if (isSecondHalf(unit)) {
            if (firstHalf != 0) {
                letters += 0x10000 + ((firstHalf - 0xd800) << 10U) + (unit - 0xdc00);
            }
            firstHalf = 0;
            continue;
        }
        firstHalf = isFirstHalf(unit) ? unit : 0;
        if (firstHalf == 0) {
            letters += unit;
        }
    }
    return letters;
}

Letters lettersOf(Bytes bytes, TagEncoding encoding) {
    if (encoding != TagEncoding::Unknown) {
        return fromUtf16(bytes, encoding == TagEncoding::Utf16BigEnd);
    }
    const Bytes text = bytes.first(static_cast<size_t>(std::ranges::find(bytes, uint8_t{0}) - bytes.begin()));
    const std::optional<Letters> letters = fromUtf8(text);
    return letters ? *letters : fromWindows(text);
}

/* --- What the game can show ------------------------------------------------------------------ */

struct Range {
    char32_t first;
    char32_t last;
};

constexpr Range shown[] = {
    {.first = ' ', .last = '~'},       /* English */
    {.first = 0xa1, .last = 0xac},     /* Latin-1 */
    {.first = 0xae, .last = 0x17f},    /* and the rest of the European letters */
    {.first = 0x400, .last = 0x45f},   /* Cyrillic */
    {.first = 0x490, .last = 0x491},   /* one more of Ukrainian */
    {.first = 0x20ac, .last = 0x20ac}, /* the euro */
    {.first = 0x3001, .last = 0x30ff}, /* Japanese */
    {.first = 0x3131, .last = 0x318e}, /* Korean */
    {.first = 0x3400, .last = 0x9fff}, /* Chinese */
    {.first = 0xac00, .last = 0xd7a3}, /* Korean */
    {.first = 0xff01, .last = 0xffee}, /* wide letters */
};

/* What a text can do without. */
constexpr Range symbols[] = {
    {.first = 0xad, .last = 0xad},       /* where a word may be divided */
    {.first = 0x300, .last = 0x36f},     /* accents that stand alone, after their letter */
    {.first = 0x200b, .last = 0x2bff},   /* arrows, hearts, stars */
    {.first = 0xe000, .last = 0xf8ff},   /* without a meaning */
    {.first = 0xfe00, .last = 0xfe0f},   /* how the one before it looks */
    {.first = 0xfeff, .last = 0xfeff},   /* the mark at the start */
    {.first = 0xfff0, .last = 0xffff},   /* what could not be read */
    {.first = 0x1d000, .last = 0x1ffff}, /* emoji */
    {.first = 0xe0000, .last = 0xe0fff}, /* parts of emoji */
};

struct Replacement {
    Range from;
    std::string_view to;
};

constexpr Replacement replacements[] = {
    {.from = {.first = 0, .last = 0x1f}, .to = " "},
    {.from = {.first = '~', .last = '~'}, .to = "-"}, /* starts a command in the texts of the game */
    {.from = {.first = 0x7f, .last = 0xa0}, .to = " "},
    {.from = {.first = 0x2000, .last = 0x200a}, .to = " "},
    {.from = {.first = 0x2010, .last = 0x2015}, .to = "-"},
    {.from = {.first = 0x2018, .last = 0x201b}, .to = "'"},
    {.from = {.first = 0x201c, .last = 0x201f}, .to = "\""},
    {.from = {.first = 0x2026, .last = 0x2026}, .to = "..."},
    {.from = {.first = 0x2028, .last = 0x2029}, .to = " "},
    {.from = {.first = 0x202f, .last = 0x202f}, .to = " "},
    {.from = {.first = 0x2032, .last = 0x2032}, .to = "'"},
    {.from = {.first = 0x3000, .last = 0x3000}, .to = " "},
};

constexpr bool isIn(char32_t letter, const Range &range) {
    return letter >= range.first && letter <= range.last;
}

bool isInAny(char32_t letter, std::span<const Range> ranges) {
    return std::ranges::any_of(ranges, [letter](const Range &range) { return isIn(letter, range); });
}

/* For one that is shown, so it has at most three bytes. */
void appendLetter(std::string &out, char32_t letter) {
    const auto more = [&](uint32_t shift) { out += static_cast<char>(0x80U | ((letter >> shift) & 0x3fU)); };
    if (letter < 0x80) {
        out += static_cast<char>(letter);
    } else if (letter < 0x800) {
        out += static_cast<char>(0xc0U | (letter >> 6U));
        more(0);
    } else {
        out += static_cast<char>(0xe0U | (letter >> 12U));
        more(6);
        more(0);
    }
}

/* With one space at a time, and none at the start or the end. */
std::string withoutGaps(std::string_view text) {
    std::string out;
    for (const char letter : text) {
        if (letter != ' ' || (!out.empty() && out.back() != ' ')) {
            out += letter;
        }
    }
    if (out.ends_with(' ')) {
        out.pop_back();
    }
    return out;
}

} // namespace

std::string readTagText(std::span<const uint8_t> bytes, TagEncoding encoding) {
    std::string text;
    for (const char32_t letter : lettersOf(bytes, encoding)) {
        const auto *const replacement =
            std::ranges::find_if(replacements, [letter](const Replacement &each) { return isIn(letter, each.from); });
        if (replacement != std::end(replacements)) {
            text += replacement->to;
        } else if (isInAny(letter, shown)) {
            appendLetter(text, letter);
        } else if (!isInAny(letter, symbols)) {
            return {};
        }
    }
    return withoutGaps(text);
}

} // namespace ol::loader
