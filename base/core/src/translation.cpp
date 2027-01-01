#include "core/translation.hpp"

#include "core/language_box.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

const Translation *current;

const Translation *load() {
    return __atomic_load_n(&current, __ATOMIC_ACQUIRE);
}

bool hasLetters(const char *text) {
    for (; *text != '\0'; text++) {
        if ((*text >= 'a' && *text <= 'z') || (*text >= 'A' && *text <= 'Z')) {
            return true;
        }
    }
    return false;
}

/* In the section for this place first. */
const char *findText(const Translation &translation, const char *text, const NumbersOf &numbers, TextContext context) {
    if (context != TextContext()) {
        if (const char *found = translation.find(keyOf(text, numbers, context))) {
            return found;
        }
    }
    return translation.find(keyOf(text, numbers));
}

/* The section for what is a Name: most languages keep those, but some write vehicles in their own letters. */
constexpr TextContext names = hashOfContext("names");

/* Where a name that has two parts, such as "Baller - Style 2", is cut, or nullptr. */
const char *secondPartOf(const char *name) {
    for (const char *at = name; *at != '\0'; at++) {
        if (at > name && at[0] == ' ' && at[1] == '-' && at[2] == ' ') {
            return at;
        }
    }
    return nullptr;
}

/* Where what stands behind the words of a text starts, such as " (12 m)" and ", 3", or nullptr. */
const char *tailOf(const char *text, const NumbersOf &numbers) {
    constexpr int32_t mostLetters = 2; /* of a unit */
    if (numbers.count() == 0) {
        return nullptr;
    }
    int32_t letters = 0;
    for (const char *at = numbers[0].first; *at != '\0'; at++) {
        const bool isLetter = (*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z');
        letters = isLetter ? letters + 1 : 0;
        if (letters > mostLetters) {
            return nullptr;
        }
    }
    const char *tail = numbers[0].first;
    while (tail > text && (tail[-1] == ' ' || tail[-1] == '(' || tail[-1] == ',' || tail[-1] == ':')) {
        tail--;
    }
    return tail > text && tail < numbers[0].first ? tail : nullptr;
}

} // namespace

Letters lettersOf(const char *text) {
    constexpr uint8_t kana = 0xE3;
    constexpr uint8_t firstKorean = 0xEA;
    constexpr uint8_t lastKorean = 0xED;
    Letters letters = Letters::European;
    for (; *text != '\0'; text++) {
        const auto byte = static_cast<uint8_t>(*text);
        if (byte == kana) {
            return Letters::Japanese;
        }
        if (byte >= firstKorean && byte <= lastKorean) {
            return Letters::Korean;
        }
        letters = isWideLetter(text) ? Letters::Chinese : letters;
    }
    return letters;
}

Translation Translation::in(const uint8_t *table, size_t size) {
    TranslationHeader header = {};
    if (size < sizeof header) {
        return {};
    }
    __builtin_memcpy(&header, table, sizeof header);
    const uint64_t wanted = sizeof header + (uint64_t{header.keyCount} * (sizeof(uint64_t) + sizeof(uint32_t))) +
                            (uint64_t{header.contextCount} * sizeof(uint64_t)) + header.textSize;
    if (header.keyCount == 0 || header.textSize == 0 || wanted > size || table[wanted - 1] != 0) {
        return {};
    }
    Translation out;
    const auto *const keys = reinterpret_cast<const uint64_t *>(table + sizeof header);
    out.keys_ = {keys, static_cast<int32_t>(header.keyCount)};
    out.contexts_ = {keys + header.keyCount, static_cast<int32_t>(header.contextCount)};
    out.places_ = reinterpret_cast<const uint32_t *>(keys + header.keyCount + header.contextCount);
    out.texts_ = reinterpret_cast<const char *>(out.places_ + header.keyCount);
    out.textSize_ = header.textSize;
    return out;
}

bool Translation::hasContext(TextContext context) const {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uint64_t each : contexts_) {
        if (TextContext{each} == context) {
            return true;
        }
    }
    return false;
}

const char *Translation::find(uint64_t key) const {
    int32_t first = 0;
    int32_t end = keys_.size();
    while (first < end) {
        const int32_t middle = first + ((end - first) / 2);
        if (keys_[middle] == key) {
            return places_[middle] < textSize_ ? texts_ + places_[middle] : nullptr;
        }
        if (keys_[middle] < key) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return nullptr;
}

void useTranslation(const Translation *translation) {
    __atomic_store_n(&current, translation, __ATOMIC_RELEASE);
}

const Translation *currentTranslation() {
    return load();
}

bool hasOwnNames() {
    const Translation *const translation = load();
    return translation && translation->hasContext(names);
}

const char *shownText(const char *english, const char *context) {
    const Translation *const translation = load();
    const char *const found = translation ? findText(*translation, english, NumbersOf(english),
                                                     context ? hashOfContext(context) : TextContext())
                                          : nullptr;
    return found ? found : english;
}

/* --- Writing ---------------------------------------------------------------------------------- */

ShownWriter::ShownWriter(char *buffer, size_t capacity, TextContext context)
    : TextWriter(buffer, capacity, load(), context) {}

TextWriter &TextWriter::append(const MenuText &text) {
    if (!translation_ || !hasLetters(text.english)) {
        return append(text.english);
    }
    const TextContext named = text.context ? hashOfContext(text.context) : TextContext();
    const TextContext context = named != TextContext() && translation_->hasContext(named) ? named : context_;
    const NumbersOf numbers(text.english);
    const char *found = findText(*translation_, text.english, numbers, context);
    if (!found) {
        const char *const tail = tailOf(text.english, numbers);
        char words[128];
        if (!tail || static_cast<size_t>(tail - text.english) >= sizeof words) {
            return append(text.english);
        }
        copyText(words, sizeof words, text.english, static_cast<size_t>(tail - text.english));
        found = findText(*translation_, words, NumbersOf(words), context);
        return append(found ? found : static_cast<const char *>(words)).append(tail);
    }
    return appendWith(found, numbers);
}

/* With the numbers in the places of {1}, {2} and so on. */
TextWriter &TextWriter::appendWith(const char *found, const NumbersOf &numbers) {
    while (*found != '\0') {
        const int32_t part = partAt(found);
        if (part > 0 && part <= numbers.count()) {
            for (int32_t i = 0; i < numbers[part - 1].length; i++) {
                append(numbers[part - 1].first[i]);
            }
            found += partSize;
            continue;
        }
        found = appendLetter(found);
    }
    return *this;
}

/* Only from the section for names, so that what the player typed is never taken for a text of the menu. */
TextWriter &TextWriter::append(Name name) {
    if (!translation_ || !name.text || !translation_->hasContext(names)) {
        return append(name.text);
    }
    const NumbersOf numbers(name.text);
    if (const char *const found = translation_->find(keyOf(name.text, numbers, names))) {
        return appendWith(found, numbers);
    }
    const char *const second = secondPartOf(name.text);
    char first[64];
    if (!second || static_cast<size_t>(second - name.text) >= sizeof first) {
        return append(name.text);
    }
    constexpr int32_t cutSize = 3; /* " - " */
    copyText(first, sizeof first, name.text, static_cast<size_t>(second - name.text));
    return append(Name{first}).append(" - ").append(Name{second + cutSize});
}

TextWriter &TextWriter::append(const RowText &text) {
    if (text.kind() == RowText::Kind::Menu) {
        return append(MenuText{text.text()});
    }
    if (text.kind() == RowText::Kind::Name) {
        return append(Name{text.text()});
    }
    const bool isShown = translation_ && text.kind() == RowText::Kind::Written;
    return append(isShown ? text.text() + textLength(text.text()) + 1 : text.text());
}

TextWriter &TextWriter::writeParts(const char *english, const TextParts &parts) {
    if (parts.count() == 0) {
        return append(MenuText{english});
    }
    const char *const found = translation_ ? findText(*translation_, english, NumbersOf(english), context_) : nullptr;
    for (const char *at = found ? found : english; *at != '\0';) {
        const int32_t part = partAt(at);
        if (part > 0 && part <= parts.count()) {
            append(parts[part - 1]);
            at += partSize;
        } else {
            at = appendLetter(at);
        }
    }
    return *this;
}

} // namespace ol
