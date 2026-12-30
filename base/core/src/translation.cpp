#include "ol/translation.hpp"

#include "ol/text.hpp"

namespace ol {

namespace {

const Translation *current;

constexpr bool isDigit(char letter) {
    return letter >= '0' && letter <= '9';
}

constexpr bool isLetter(char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

bool hasLetters(const char *text) {
    for (; *text != '\0'; text++) {
        if (isLetter(*text)) {
            return true;
        }
    }
    return false;
}

/* FNV-1a, as in make_tables.py. */
class Hash {
  public:
    void add(char letter) {
        constexpr uint64_t prime = 0x100000001B3;
        value_ = (value_ ^ static_cast<uint8_t>(letter)) * prime;
    }

    [[nodiscard]] uint64_t value() const { return value_; }

  private:
    uint64_t value_ = 0xCBF29CE484222325;
};

/* nullptr when it is not in the table. */
const char *find(const Translation &translation, uint64_t key) {
    int32_t first = 0;
    int32_t end = translation.keys.size();
    while (first < end) {
        const int32_t middle = first + ((end - first) / 2);
        const uint64_t found = translation.keys[middle];
        if (found == key) {
            return translation.letters + translation.places[middle];
        }
        if (found < key) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return nullptr;
}

const char *findWhole(const Translation &translation, const char *text) {
    Hash hash;
    for (; *text != '\0'; text++) {
        hash.add(*text);
    }
    return find(translation, hash.value());
}

/* For a text with numbers in it, each of which is # in the table. */
bool writeWithNumbers(const Translation &translation, const char *text, TextWriter &out) {
    Hash hash;
    bool hasNumber = false;
    for (const char *at = text; *at != '\0';) {
        if (*at == '#') {
            return false;
        }
        if (!isDigit(*at)) {
            hash.add(*at++);
            continue;
        }
        hasNumber = true;
        hash.add('#');
        while (isDigit(*at)) {
            at++;
        }
    }
    const char *to = hasNumber ? find(translation, hash.value()) : nullptr;
    if (!to) {
        return false;
    }
    for (; *to != '\0'; to++) {
        if (*to != '#') {
            out.append(*to);
            continue;
        }
        while (*text != '\0' && !isDigit(*text)) {
            text++;
        }
        while (isDigit(*text)) {
            out.append(*text++);
        }
    }
    return true;
}

bool writeSimple(const Translation &translation, const char *text, TextWriter &out) {
    if (const char *whole = findWhole(translation, text)) {
        out.append(whole);
        return true;
    }
    return writeWithNumbers(translation, text, out);
}

constexpr int32_t mostParts = 3;

struct Part {
    const char *first = nullptr;
    size_t length = 0;
};

constexpr bool isPart(const char *pattern) {
    return pattern[0] == '{' && pattern[1] == '}';
}

/* Whether the text goes on like the pattern, up to its next part. Returns how many letters that are, or -1. */
int32_t lengthOfSame(const char *text, const char *pattern) {
    int32_t length = 0;
    while (pattern[length] != '\0' && !isPart(pattern + length)) {
        if (text[length] != pattern[length]) {
            return -1;
        }
        length++;
    }
    return length;
}

/* Finds what stands for each {} of the pattern. */
bool matches(const char *text, const char *pattern, Part (&parts)[mostParts]) {
    int32_t count = 0;
    int32_t same = lengthOfSame(text, pattern);
    if (same < 0) {
        return false;
    }
    text += same;
    pattern += same;
    while (isPart(pattern)) {
        pattern += 2;
        if (count == mostParts) {
            return false;
        }
        Part &part = parts[count++];
        part.first = text;
        same = -1;
        while (*text != '\0') {
            text++;
            same = lengthOfSame(text, pattern);
            /* What ends the pattern has to end the text too. */
            if (same >= 0 && (isPart(pattern + same) || text[same] == '\0')) {
                break;
            }
            same = -1;
        }
        if (same < 0) {
            return false;
        }
        part.length = static_cast<size_t>(text - part.first);
        text += same;
        pattern += same;
    }
    return *text == '\0' && *pattern == '\0';
}

bool writeWithParts(const Translation &translation, const char *text, TextWriter &out) {
    for (const TranslatedPattern &pattern : translation.patterns) {
        Part parts[mostParts];
        if (!matches(text, pattern.from, parts)) {
            continue;
        }
        int32_t next = 0;
        for (const char *to = pattern.to; *to != '\0'; to++) {
            if (!isPart(to)) {
                out.append(*to);
                continue;
            }
            to++;
            char part[200];
            copyText(part, sizeof part, parts[next].first, parts[next].length);
            next++;
            if (!writeSimple(translation, part, out)) {
                out.append(part);
            }
        }
        return true;
    }
    return false;
}

} // namespace

void useTranslation(const Translation *translation) {
    __atomic_store_n(&current, translation, __ATOMIC_RELEASE);
}

bool isTranslated() {
    return __atomic_load_n(&current, __ATOMIC_ACQUIRE) != nullptr;
}

Translated::Translated(const char *text) : text_(text) {
    const Translation *const translation = __atomic_load_n(&current, __ATOMIC_ACQUIRE);
    if (!translation || !text || !hasLetters(text)) {
        return;
    }
    if (const char *whole = findWhole(*translation, text)) {
        text_ = whole;
        return;
    }
    TextWriter out(buffer_);
    if (writeWithNumbers(*translation, text, out) || writeWithParts(*translation, text, out)) {
        text_ = buffer_;
    }
}

} // namespace ol
