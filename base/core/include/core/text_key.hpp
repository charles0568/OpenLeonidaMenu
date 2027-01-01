#pragma once

#include "ol/text.hpp"
#include "ol/types.hpp"

/*
 * What a text of the menu is found by in a language file. The loader makes the table and the core looks things up in
 * it, so both use this.
 *
 * A number that stands alone counts as {1}, the next one as {2}: "Door 3" is found as "Door {1}", whatever the number.
 * One that belongs to a word, as in R2 or 4x4, is a part of the word. A text that has {1} in it stays as it is.
 */

namespace ol {

/* FNV-1a */
class TextHash {
  public:
    constexpr TextHash() = default;
    explicit constexpr TextHash(uint64_t start) : value_(start) {}

    constexpr void add(char letter) {
        constexpr uint64_t prime = 0x100000001B3;
        value_ = (value_ ^ static_cast<uint8_t>(letter)) * prime;
    }

    constexpr void add(const char *text) {
        for (; *text != '\0'; text++) {
            add(*text);
        }
    }

    [[nodiscard]] constexpr uint64_t value() const { return value_; }

  private:
    uint64_t value_ = 0xCBF29CE484222325;
};

/* Of the section [texts.<name>]. The texts in it have keys that start from there. */
constexpr TextContext hashOfContext(const char *name) {
    TextHash hash;
    hash.add(name);
    hash.add('\n'); /* no text has one */
    return TextContext{hash.value()};
}

/* The number of the {1} that a text starts with, or 0. */
constexpr int32_t partAt(const char *text) {
    return text[0] == '{' && text[1] >= '1' && text[1] <= '9' && text[2] == '}' ? text[1] - '0' : 0;
}
inline constexpr int32_t partSize = 3; /* {1} */

/* Finds the numbers of a text. */
class NumbersOf {
  public:
    static constexpr int32_t most = 9;

    struct Number {
        const char *first = nullptr;
        int32_t length = 0;
    };

    explicit constexpr NumbersOf(const char *text) {
        char before = ' ';
        for (const char *at = text; *at != '\0' && count_ < most;) {
            if (partAt(at) != 0) {
                count_ = 0;
                return;
            }
            const int32_t length = isDigit(*at) ? lengthAt(at) : 0;
            if (length > 0 && !isLetter(before) && !isLetter(at[length])) {
                numbers_[count_++] = {.first = at, .length = length};
            }
            at += length > 0 ? length : 1;
            before = at[-1];
        }
    }

    [[nodiscard]] constexpr int32_t count() const { return count_; }
    constexpr const Number &operator[](int32_t index) const { return numbers_[index]; }

  private:
    static constexpr bool isDigit(char letter) { return letter >= '0' && letter <= '9'; }
    static constexpr bool isLetter(char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || letter == '_';
    }

    /* Also of "10,000" and "0.25". */
    static constexpr int32_t lengthAt(const char *text) {
        int32_t length = 0;
        while (isDigit(text[length]) || ((text[length] == '.' || text[length] == ',') && isDigit(text[length + 1]))) {
            length++;
        }
        return length;
    }

    Number numbers_[most];
    int32_t count_ = 0;
};

/* The key of a text, for one place or for all. */
constexpr uint64_t keyOf(const char *text, const NumbersOf &numbers, TextContext context = TextContext()) {
    TextHash hash = context != TextContext() ? TextHash(context.hash) : TextHash();
    int32_t next = 0;
    while (*text != '\0') {
        if (next < numbers.count() && text == numbers[next].first) {
            text += numbers[next++].length;
            hash.add('{');
            hash.add(static_cast<char>('0' + next));
            hash.add('}');
        } else {
            hash.add(*text++);
        }
    }
    return hash.value();
}

} // namespace ol
