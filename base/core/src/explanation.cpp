#include "core/explanation.hpp"

#include "core/html.hpp"

namespace ol {

namespace {

/* In stage units at a scale of 100%. */
constexpr float paddingSide = 20.0F;
constexpr float paddingTop = 6.0F;

/* Of the font size. */
constexpr float lineHeight = 1.3F;
constexpr float fieldHeight = 1.45F; /* what the engine needs for a line of text */

/* In UTF-8, every byte of a letter but the first one has these two bits. */
constexpr bool startsLetter(char byte) {
    return (static_cast<uint8_t>(byte) & 0xC0U) != 0x80U;
}

constexpr float stripHeight(float size, int32_t lines, float scale) {
    return (static_cast<float>(lines) * size * lineHeight) + (2.0F * scale * paddingTop);
}

} // namespace

bool ExplanationText::create(const gfx::Object &menu) {
    for (gfx::Text &line : lines_) {
        if (!line.create(menu)) {
            return false;
        }
    }
    return true;
}

void ExplanationText::release() {
    for (gfx::Text &line : lines_) {
        line.release();
    }
}

/* The height of the box is the same for all lines. */
void ExplanationText::placeLine(int32_t index, const char *text, Box box, uint32_t color) const {
    box.height = static_cast<float>(size_) * fieldHeight;
    const TextSpan span = {.text = text, .size = size_, .color = color, .font = fit_.font};
    char html[htmlCapacity];
    TextWriter out(html);
    writeHtmlLine(out, Align::Left, {&span, 1});
    lines_[index].place(html, box);
}

/* The first line measures the texts, which then get their real place in the same render. */
bool ExplanationText::fits(const char *text) const {
    placeLine(0, text, {.width = fit_.room}, 0);
    return lines_[0].textWidth() <= fit_.room;
}

/* Fills the first line with as many words, or Chinese letters and the like, as it has room for. Returns whether the
 * others fit on the second one. */
bool ExplanationText::divideAt(float size) {
    size_ = static_cast<int32_t>(size);
    second_ = nullptr;
    TextWriter(first_).append(text_);
    if (fits(first_)) {
        return true;
    }
    for (size_t end = textLength(text_); end > 0; end--) {
        if (text_[end] == '\0' || !startsLetter(text_[end]) || !canBreakAt(text_, end)) {
            continue;
        }
        first_[end] = '\0';
        if (fits(first_)) {
            second_ = &text_[end + (text_[end] == ' ' ? 1 : 0)];
            return fits(second_);
        }
    }
    TextWriter(first_).append(text_);
    return false;
}

void ExplanationText::divide(const char *text) {
    constexpr float smaller = 0.92F;
    constexpr float smallest = 0.6F; /* of the size it would like to have */
    TextWriter(text_).append(text);
    float size = fit_.size;
    while (!divideAt(size) && size * smaller >= fit_.size * smallest) {
        size *= smaller;
    }
}

float ExplanationText::measure(const char *text, const Panel &panel, const TextStyle &style) {
    const Fit fit = {
        .room = panel.frame.width - (2.0F * panel.scale * paddingSide),
        .size = panel.scale * static_cast<float>(style.size),
        .font = style.font,
    };
    if (text[0] == '\0') {
        return 0.0F;
    }
    if (fit != fit_ || !sameText(text, text_)) {
        fit_ = fit;
        divide(text);
    }
    return stripHeight(static_cast<float>(size_), second_ ? 2 : 1, panel.scale);
}

void ExplanationText::place(const Box &strip, const Panel &panel, uint32_t color) const {
    const char *const texts[mostLines] = {first_, second_};
    for (int32_t i = 0; i < mostLines; i++) {
        if (strip.height > 0.0F && texts[i]) {
            const float down = (static_cast<float>(i) * lineHeight) - ((fieldHeight - lineHeight) * 0.5F);
            const Box line = {
                .x = strip.x + (panel.scale * paddingSide),
                .y = strip.y + (panel.scale * paddingTop) + (static_cast<float>(size_) * down),
                .width = fit_.room,
            };
            placeLine(i, texts[i], line, color);
        } else {
            lines_[i].setVisible(false);
        }
    }
}

Box ExplanationText::show(const char *text, const Panel &panel, const Theme &theme, const TextBarLook &look) {
    const float height = measure(text, panel, look.style);
    const float highest = stripHeight(panel.scale * static_cast<float>(look.style.size), mostLines, panel.scale);
    const Box strip = height > 0.0F ? panel.strip(theme, height, highest) : Box{};
    place(strip, panel, look.text);
    return strip;
}

Box ExplanationText::showMessage(const char *text, const Panel &panel, const Theme &theme, const TextBarLook &look) {
    const float height = measure(text, panel, look.style);
    Box strip = panel.strip(theme, height, height);
    if (strip.height == 0.0F) {
        strip.height = height;
        strip.y = panel.frame.bottom() - height;
    }
    place(strip, panel, look.text);
    return strip;
}

Box ExplanationText::showAlone(const char *text, const Panel &panel, const TextBarLook &look) {
    Box strip = panel.frame;
    strip.height = measure(text, panel, look.style);
    place(strip, panel, look.text);
    return strip;
}

} // namespace ol
