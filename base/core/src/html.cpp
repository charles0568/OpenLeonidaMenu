#include "core/html.hpp"

#include "ol/translation.hpp"

namespace ol {

namespace {

constexpr uint32_t slashColor = 0x8C8C8C;

const char *nameOf(Align align) {
    switch (align) {
    case Align::Center:
        return "center";
    case Align::Right:
        return "right";
    default:
        return "left";
    }
}

/* Some fonts of the game have Chinese, Japanese and Korean letters while it runs in that language. These never do. */
constexpr bool isEuropeanOnly(TextFont font) {
    return font == TextFont::Condensed || font == TextFont::Headline || font == TextFont::Handwriting;
}

bool hasAsianLetters(const char *text) {
    constexpr uint8_t firstByte = 0xE3; /* in UTF-8, the first one of Japanese; Chinese and Korean come after it */
    for (; text && *text; text++) {
        if (static_cast<uint8_t>(*text) >= firstByte) {
            return true;
        }
    }
    return false;
}

/* The game knows its fonts by number. */
int32_t numberOf(TextFont font, const char *text) {
    constexpr int32_t numbers[] = {30, 12, 13, 15, 14, 21, 22, 19, 26};
    constexpr int32_t asianNumber = 11;
    static_assert(count(numbers) == static_cast<int32_t>(TextFont::Handwriting) + 1, "every font needs its number");
    return isEuropeanOnly(font) && hasAsianLetters(text) ? asianNumber : numbers[static_cast<int32_t>(font)];
}

void writeEscaped(TextWriter &out, const char *text) {
    for (; text && *text; text++) {
        switch (*text) {
        case '&':
            out.append("&amp;");
            break;
        case '<':
            out.append("&lt;");
            break;
        case '>':
            out.append("&gt;");
            break;
        default:
            out.append(*text);
            break;
        }
    }
}

} // namespace

void writeHtmlFont(TextWriter &out, const TextSpan &span) {
    const Translated text(span.text);
    out.append(R"(<font face="$font)", numberOf(span.font, text.text()), R"(" size=")", span.size, R"(" color=")");
    out.append(HexColor{span.color}).append("\">");
    writeEscaped(out, text.text());
    out.append("</font>");
}

void writeHtmlLine(TextWriter &out, Align align, List<const TextSpan> spans) {
    out.append("<p align=\"", nameOf(align), "\">");
    for (const TextSpan &span : spans) {
        writeHtmlFont(out, span);
    }
    out.append("</p>");
}

void writeHtmlChoice(TextWriter &out, const TextSpan &name, int32_t position, int32_t count) {
    char chosen[128];
    char total[16];
    TextWriter(chosen).append(Translated(name.text).text(), "   ", position);
    TextWriter(total).append(count);
    const TextSpan spans[] = {
        {.text = chosen, .size = name.size, .color = name.color, .font = name.font},
        {.text = " / ", .size = name.size, .color = slashColor, .font = name.font},
        {.text = total, .size = name.size, .color = name.color, .font = name.font},
    };
    writeHtmlLine(out, Align::Right, spans);
}

} // namespace ol
