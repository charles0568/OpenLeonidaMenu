#include "ol/text.hpp"

namespace ol {

namespace {

/* Every byte of a letter in UTF-8 but the first one. */
constexpr bool isInsideLetter(char byte) {
    return (static_cast<uint8_t>(byte) & 0xC0U) == 0x80U;
}

} // namespace

size_t textLength(const char *text) {
    size_t length = 0;
    while (text[length]) {
        length++;
    }
    return length;
}

bool sameText(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

bool sameBytes(const void *a, const void *b, size_t size) {
    const auto *x = static_cast<const uint8_t *>(a);
    const auto *y = static_cast<const uint8_t *>(b);
    for (size_t i = 0; i < size; i++) {
        if (x[i] != y[i]) {
            return false;
        }
    }
    return true;
}

bool hasAsianLetters(const char *text) {
    for (; *text; text++) {
        if (isWideLetter(text)) {
            return true;
        }
    }
    return false;
}

int32_t letterSize(const char *text) {
    constexpr int32_t most = 4;
    int32_t size = *text != '\0' ? 1 : 0;
    while (size > 0 && size < most && isInsideLetter(text[size])) {
        size++;
    }
    return size;
}

bool isWideLetter(const char *text) {
    constexpr uint8_t firstByte = 0xE3; /* in UTF-8, the first one of Japanese; Chinese and Korean come after it */
    return static_cast<uint8_t>(*text) >= firstByte;
}

namespace {

/* Whether a text starts with one of these letters. */
bool startsWithOneOf(const char *text, const char *letters) {
    const int32_t length = letterSize(text);
    for (; *letters != '\0'; letters += letterSize(letters)) {
        if (letterSize(letters) == length && sameBytes(text, letters, static_cast<size_t>(length))) {
            return true;
        }
    }
    return false;
}

} // namespace

bool canBreakAt(const char *text, size_t place) {
    constexpr char closing[] = "，。、！？：；）」』”’》％…ー,.!?:;)%";
    constexpr char opening[] = "（「『“‘《(";
    if (text[place] == ' ') {
        return true;
    }
    size_t before = place - 1;
    while (before > 0 && isInsideLetter(text[before])) {
        before--;
    }
    return text[before] != ' ' && (isWideLetter(&text[before]) || isWideLetter(&text[place])) &&
           !startsWithOneOf(&text[place], closing) && !startsWithOneOf(&text[before], opening);
}

char nextPlainLetter(const char *&text) {
    constexpr uint8_t accentedLetters = 0xC3; /* the first byte of those in European languages */
    constexpr char withoutAccents[] = "aaaaaaaceeeeiiiidnooooo ouuuuyty";
    const char letter = *text++;
    if (static_cast<uint8_t>(letter) == accentedLetters && *text != '\0') {
        return withoutAccents[static_cast<uint8_t>(*text++) & 0x1FU];
    }
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

void copyText(char *out, size_t size, const char *text, size_t length) {
    size_t end = length;
    if (end >= size) {
        end = size - 1;
        while (end > 0 && isInsideLetter(text[end])) {
            end--;
        }
    }
    for (size_t i = 0; i < size; i++) {
        const char byte = i < end ? text[i] : '\0';
        out[i] = i < end && static_cast<uint8_t>(byte) < ' ' ? ' ' : byte;
    }
}

TextWriter::TextWriter(char *buffer, size_t capacity) : buffer_(buffer), capacity_(capacity) {
    if (capacity > 0) {
        buffer[0] = '\0';
    }
}

TextWriter &TextWriter::append(char character) {
    if (length_ + 1 < capacity_) {
        buffer_[length_++] = character;
        buffer_[length_] = '\0';
    }
    return *this;
}

TextWriter &TextWriter::append(const char *text) {
    while (*text != '\0') {
        text = appendLetter(text);
    }
    return *this;
}

/* A letter that does not fit any more is left out as a whole, and so is all that follows. */
const char *TextWriter::appendLetter(const char *text) {
    const int32_t size = letterSize(text);
    if (length_ + static_cast<size_t>(size) >= capacity_) {
        capacity_ = length_ + 1;
        return text + size;
    }
    for (int32_t i = 0; i < size; i++) {
        append(text[i]);
    }
    return text + size;
}

TextWriter &TextWriter::append(HexColor color) {
    append('#');
    for (uint32_t bits = 24; bits > 0; bits -= 4) {
        append("0123456789ABCDEF"[(color.color >> (bits - 4)) & 0xFU]);
    }
    return *this;
}

TextWriter &TextWriter::append(Hex hex) {
    constexpr uint32_t digitBits = 4;
    uint32_t bits = digitBits;
    while (bits < 64 && (hex.number >> bits) != 0) {
        bits += digitBits;
    }
    append("0x");
    while (bits > 0) {
        bits -= digitBits;
        append("0123456789abcdef"[(hex.number >> bits) & 0xFU]);
    }
    return *this;
}

void TextWriter::appendDigits(uint64_t number, int32_t minDigits) {
    char digits[24];
    int32_t count = 0;
    do {
        digits[count++] = static_cast<char>('0' + (number % 10));
        number /= 10;
    } while (number != 0 || count < minDigits);
    while (count > 0) {
        append(digits[--count]);
    }
}

TextWriter &TextWriter::appendInteger(int64_t number) {
    auto magnitude = static_cast<uint64_t>(number);
    if (number < 0) {
        append('-');
        magnitude = 0 - magnitude;
    }
    appendDigits(magnitude, 1);
    return *this;
}

TextWriter &TextWriter::appendFixed(float number, int32_t decimals) {
    if (number != number) {
        return append("nan");
    }
    if (decimals < 0) {
        decimals = 0;
    }
    if (decimals > maxDecimals) {
        decimals = maxDecimals;
    }

    const bool negative = number < 0.0F;
    const double magnitude = negative ? -static_cast<double>(number) : static_cast<double>(number);
    uint64_t scale = 1;
    for (int32_t i = 0; i < decimals; i++) {
        scale *= 10;
    }

    const double scaled = (magnitude * static_cast<double>(scale)) + 0.5;
    if (scaled >= 9.0e18) {
        return append(negative ? "-inf" : "inf");
    }
    const auto total = static_cast<uint64_t>(scaled);
    if (negative && total != 0) {
        append('-');
    }
    appendDigits(total / scale, 1);
    if (decimals > 0) {
        append('.');
        appendDigits(total % scale, decimals);
    }
    return *this;
}

namespace {

/* Steps over a sign. Returns whether it is a minus. */
bool takeSign(const char *&text, size_t &length) {
    if (length > 0 && (*text == '-' || *text == '+')) {
        length--;
        return *text++ == '-';
    }
    return false;
}

constexpr bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

} // namespace

bool parseInteger(const char *text, size_t length, int64_t &out) {
    const bool negative = takeSign(text, length);
    if (length == 0) {
        return false;
    }
    uint64_t value = 0;
    for (size_t i = 0; i < length; i++) {
        if (!isDigit(text[i]) || value > (UINT64_MAX / 10)) {
            return false;
        }
        value = (value * 10) + static_cast<uint64_t>(text[i] - '0');
    }
    out = static_cast<int64_t>(negative ? 0 - value : value);
    return true;
}

bool parseFloat(const char *text, size_t length, float &out) {
    const bool negative = takeSign(text, length);
    double value = 0.0;
    double place = 0.0;
    size_t digits = 0;
    for (size_t i = 0; i < length; i++) {
        const char character = text[i];
        if (character == '.' && place == 0.0) {
            place = 0.1;
            continue;
        }
        if (!isDigit(character)) {
            return false;
        }
        const double digit = character - '0';
        if (place == 0.0) {
            value = (value * 10.0) + digit;
        } else {
            value += place * digit;
            place *= 0.1;
        }
        digits++;
    }
    if (digits == 0) {
        return false;
    }
    out = static_cast<float>(negative ? -value : value);
    return true;
}

bool parseColor(const char *text, size_t length, uint32_t &out) {
    constexpr size_t whole = 7;
    if (length != whole || text[0] != '#') {
        return false;
    }
    uint32_t color = 0;
    for (size_t i = 1; i < length; i++) {
        const char digit = text[i];
        const bool isLetter = (digit >= 'A' && digit <= 'F') || (digit >= 'a' && digit <= 'f');
        if (!isLetter && !isDigit(digit)) {
            return false;
        }
        const uint32_t value = static_cast<uint8_t>(digit) & 0xFU; /* a letter has 1 to 6 there */
        color = (color << 4U) | (isLetter ? value + 9 : value);
    }
    out = color;
    return true;
}

} // namespace ol
