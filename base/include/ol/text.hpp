#pragma once

#include "ol/types.hpp"

/* Text and numbers without the C library. */

namespace ol {

size_t textLength(const char *text);
bool sameText(const char *a, const char *b);
bool sameBytes(const void *a, const void *b, size_t size);

/* Whether a UTF-8 text has Chinese, Japanese or Korean letters. */
bool hasAsianLetters(const char *text);

/* Takes one letter off a UTF-8 text, in lower case and without its accent. */
char nextPlainLetter(const char *&text);

/* Copies as much of a text as there is room for, without half a letter at the end. Line breaks and the like become
 * spaces. */
void copyText(char *out, size_t size, const char *text, size_t length);

template <size_t size> void copyText(char (&out)[size], const char *text) {
    copyText(out, size, text, textLength(text));
}

/* How many bytes the letter at the start of a UTF-8 text has. */
int32_t letterSize(const char *text);

/* Whether that is a Chinese, Japanese or Korean one, which is about as wide as two others. */
bool isWideLetter(const char *text);

/* Whether a line may end before the letter at this place, which is not the first one: at a space, or beside a wide
 * letter. No line starts with a comma or the like, and none ends with an opening bracket. */
bool canBreakAt(const char *text, size_t place);

/* Writes a number as hexadecimal, such as an address: append(Hex{address}) */
struct Hex {
    uint64_t number;
};

/* Writes a number with so many digits behind the point: append(Decimal{speed, 1}) */
struct Decimal {
    float number;
    int32_t decimals;
};

/* A text that is the same in every language: what the player typed, a song, or a name that the game gave. */
struct Name {
    const char *text;
};

/* A text of the menu as it is in the code, in English. It is shown in the language of the menu. For a word that means
 * something else there than in other places, `context` names a section of the language files: see LANGUAGES.md. */
struct MenuText {
    explicit constexpr MenuText(const char *english, const char *context = nullptr)
        : english(english), context(context) {}

    const char *english;
    const char *context;
};

/* What a row or a page says: a text of the menu, a Name, or what a LabelRoom made. */
class RowText {
  public:
    enum class Kind : uint8_t { Menu, Name, Written };

    constexpr RowText() = default;
    explicit(false) constexpr RowText(const char *english) : text_(english) {}
    explicit(false) constexpr RowText(Name name) : text_(name.text), kind_(Kind::Name) {}
    constexpr RowText(const char *text, Kind kind) : text_(text), kind_(kind) {}

    /* In English, unless it is a Name. */
    [[nodiscard]] constexpr const char *text() const { return text_; }
    [[nodiscard]] constexpr Kind kind() const { return kind_; }

    /* For its words after they were copied to another place. */
    [[nodiscard]] constexpr RowText at(const char *copy) const {
        return {copy, kind_ == Kind::Name ? Kind::Name : Kind::Menu};
    }

    // NOLINTNEXTLINE(misc-explicit-constructor): what only takes a text gets the words
    constexpr operator const char *() const { return text_; }

  private:
    const char *text_ = "";
    Kind kind_ = Kind::Menu;
};

/* One of the names of a choice. */
constexpr RowText textAt(const Names &names, int32_t index) {
    return {names[index], names.areTexts() ? RowText::Kind::Menu : RowText::Kind::Name};
}

class NumbersOf;
class Translation;
class TextParts;

/* The section of a language file with the texts for one page: what contextOf() says. It is a type of its own, as a
 * number could be taken for the size of a buffer. */
struct TextContext {
    constexpr TextContext() = default; /* no section */
    explicit constexpr TextContext(uint64_t hash) : hash(hash) {}

    constexpr bool operator==(const TextContext &) const = default;

    uint64_t hash = 0;
};

/* Writes a color as #RRGGBB: append(HexColor{color}) */
struct HexColor {
    uint32_t color;
};

/*
 * Builds text in an array, and cuts it off when that is full:
 *
 *     char line[64];
 *     TextWriter(line).append(speed, " km/h");
 *
 * append() writes everything as it is. write() is for the texts of the menu, which have another order of words in other
 * languages. {1} stands for the first thing behind the text, {2} for the second one:
 *
 *     out.write("{1} of {2} places taken", taken, places);
 *     out.write("Door {1}: {2}", door, MenuText{isOpen ? "open" : "closed"});
 *
 * Whoever makes the writer decides about the language. What the menu shows is in the one that the player chose, and
 * what other programs get is in English.
 */
class TextWriter {
  public:
    static constexpr int32_t maxDecimals = 6;

    TextWriter(char *buffer, size_t capacity);

    template <size_t size> explicit TextWriter(char (&buffer)[size]) : TextWriter(buffer, size) {}

    TextWriter &append(const char *text);
    TextWriter &append(char character);
    TextWriter &append(Hex hex);
    TextWriter &append(HexColor color);
    TextWriter &append(Decimal decimal) { return appendFixed(decimal.number, decimal.decimals); }
    TextWriter &append(Name name);
    TextWriter &append(const MenuText &text);
    TextWriter &append(const RowText &text);

    /* A const char * behind the text is written as it is. */
    template <typename... Parts> TextWriter &write(const char *english, const Parts &...parts);

    template <typename T>
        requires(__is_integral(T))
    TextWriter &append(T number) {
        return appendInteger(number);
    }

    template <typename First, typename Second, typename... Rest>
    TextWriter &append(const First &first, const Second &second, const Rest &...rest) {
        append(first);
        append(second);
        (append(rest), ...);
        return *this;
    }

    TextWriter &appendFixed(float number, int32_t decimals);

    [[nodiscard]] const char *text() const { return buffer_; }
    [[nodiscard]] size_t length() const { return length_; }

    /* When it is, some of the text may be missing. */
    [[nodiscard]] bool isFull() const { return length_ + 1 >= capacity_; }

  protected:
    TextWriter(char *buffer, size_t capacity, const Translation *translation, TextContext context)
        : TextWriter(buffer, capacity) {
        translation_ = translation;
        context_ = context;
    }

  private:
    friend class TextParts;

    TextWriter &writeParts(const char *english, const TextParts &parts);
    TextWriter &appendWith(const char *found, const NumbersOf &numbers);
    /* Returns the text behind it. */
    const char *appendLetter(const char *text);
    TextWriter &appendInteger(int64_t number);
    void appendDigits(uint64_t number, int32_t minDigits);

    char *buffer_;
    size_t capacity_;
    size_t length_ = 0;
    const Translation *translation_ = nullptr; /* or nullptr for English */
    TextContext context_;
};

/* A TextWriter in the language that the player chose, for a text that you put on the screen yourself. */
class ShownWriter : public TextWriter {
  public:
    ShownWriter(char *buffer, size_t capacity, TextContext context = TextContext());

    template <size_t size>
    explicit ShownWriter(char (&buffer)[size], TextContext context = TextContext())
        : ShownWriter(buffer, size, context) {}
};
static_assert(!__is_constructible(ShownWriter, char *, TextContext), "a context is not the size of the buffer");

/* A text of the menu in that language, without a copy. It is only valid in this frame. */
const char *shownText(const char *english, const char *context = nullptr);

/* What stands behind a text for write(). */
class TextParts {
  public:
    static constexpr int32_t most = 9;

    template <typename... Parts> explicit TextParts(const TextWriter &out, const Parts &...parts) {
        static_assert(sizeof...(Parts) <= most, "a text can have nine parts");
        (add(out, parts), ...);
    }

    [[nodiscard]] int32_t count() const { return count_; }

    /* From 0. */
    [[nodiscard]] const char *operator[](int32_t index) const { return &text_[starts_[index]]; }

  private:
    template <typename Part> void add(const TextWriter &out, const Part &part) {
        TextWriter writer(&text_[used_], sizeof text_ - used_, out.translation_, out.context_);
        writer.append(part);
        starts_[count_++] = used_;
        used_ += writer.length() + (used_ + writer.length() + 1 < sizeof text_ ? 1 : 0);
    }

    char text_[256] = {};
    size_t starts_[most] = {};
    size_t used_ = 0;
    int32_t count_ = 0;
};

template <typename... Parts> TextWriter &TextWriter::write(const char *english, const Parts &...parts) {
    return writeParts(english, TextParts(*this, parts...));
}

/* Room for a label that is put together, when a page is opened:
 *
 *     LabelRoom<64> label;
 *     items[0] = Action(label.write("Door {1}: {2}", door, MenuText{state}), use);
 */
template <size_t size> class LabelRoom {
  public:
    template <typename... Parts> RowText write(const char *english, const Parts &...parts) {
        return write([&](TextWriter &out) { out.write(english, parts...); });
    }

    /* The function is called twice, once for each language. */
    template <typename Write>
        requires requires(Write write, TextWriter &out) { write(out); }
    RowText write(Write write) {
        TextWriter english(text_, size);
        write(english);
        ShownWriter shown(&text_[english.length() + 1], sizeof text_ - english.length() - 1);
        write(shown);
        return {text_, RowText::Kind::Written};
    }

    /* For a label whose own room is used for something else later. */
    RowText copy(const RowText &label) {
        if (label.kind() != RowText::Kind::Written) {
            return label.at(TextWriter(text_, size).append(label.text()).text());
        }
        return write([&](TextWriter &out) { out.append(label); });
    }

  private:
    char text_[size * 3] = {}; /* in English, and behind the zero as the player sees it */
};

/* Read all of a text as a number. False when any character is not part of one. */
bool parseInteger(const char *text, size_t length, int64_t &out);
bool parseFloat(const char *text, size_t length, float &out);

/* The same for a color as HexColor writes it. */
bool parseColor(const char *text, size_t length, uint32_t &out);

} // namespace ol
