#include "ol/look.hpp"
#include "core/themes.hpp"
#include "ol/theme.hpp"

namespace ol {

namespace {

constexpr uint32_t black = 0x101010;
constexpr uint32_t white = 0xFFFFFF;

/* Calls `visit` with everything that has the color of a part. The first one stands for the others. The look may be
 * const. */
template <typename AnyLook, typename Visit> void visitColors(AnyLook &look, ColoredPart part, Visit visit) {
    auto &row = look.row;
    auto &selected = look.selectedRow;
    auto &wheel = look.wheel;
    switch (part) {
    case ColoredPart::TitleBar:
        return visit(look.title.bar.background.from, look.title.bar.background.to, look.card.title.background.from,
                     look.card.title.background.to);
    case ColoredPart::TitleText:
        return visit(look.title.bar.text, look.title.counter, look.card.title.text, wheel.title);
    case ColoredPart::SelectionLeft:
        return visit(look.selection.background.from, wheel.selectedSlice.background.from);
    case ColoredPart::SelectionRight:
        return visit(look.selection.background.to, wheel.selectedSlice.background.to,
                     selected.switchOff.background.from, selected.switchOff.background.to, selected.switchOn.knob);
    case ColoredPart::SelectionMark:
        return visit(look.selection.edge.color);
    case ColoredPart::SelectedText:
        return visit(selected.text, selected.icon, selected.slider.knob, wheel.selectedSlice.text,
                     wheel.selectedSlice.icon);
    case ColoredPart::SelectedValues:
        return visit(selected.value, selected.arrow, selected.circle, selected.checkmark, wheel.selectedSlice.state);
    case ColoredPart::SelectedControls:
        return visit(selected.switchOn.background.from, selected.switchOn.background.to, selected.switchOn.border,
                     selected.slider.filled, selected.changedDot, look.selection.flash);
    case ColoredPart::Background:
        return visit(look.menu.background.from, look.menu.background.to, row.switchOff.background.from,
                     row.switchOff.background.to, row.switchOn.knob, look.scrollbar.background.from,
                     look.scrollbar.background.to, look.card.background.from, look.card.background.to,
                     wheel.slice.background.from, wheel.slice.background.to, wheel.middle.background.from,
                     wheel.middle.background.to);
    case ColoredPart::RowText:
        return visit(row.text, row.slider.knob, wheel.slice.text, look.card.bars.text, look.colorPicker.text);
    case ColoredPart::ValueText:
        return visit(row.value, row.arrow, row.circle, row.checkmark, wheel.slice.state, wheel.middle.text,
                     look.card.bars.value, look.colorPicker.value);
    case ColoredPart::Controls:
        return visit(row.switchOn.background.from, row.switchOn.background.to, row.switchOn.border, row.slider.filled,
                     row.changedDot, look.scrollbar.bar, wheel.switchedOn, look.card.bars.filled);
    case ColoredPart::Icons:
        return visit(row.icon, wheel.slice.icon);
    case ColoredPart::HeadingText:
        return visit(look.heading.text);
    case ColoredPart::HeadingLines:
        return visit(look.heading.lines.color);
    case ColoredPart::QuietText:
        return visit(row.disabled, row.counter, row.sampleBorder, row.switchOff.border, row.switchOff.knob,
                     look.title.previousPage, wheel.slice.disabled, wheel.page, look.colorPicker.border);
    case ColoredPart::ButtonBar:
        return visit(look.buttonHints.background.from, look.buttonHints.background.to);
    case ColoredPart::ButtonText:
        return visit(look.buttonHints.text);
    case ColoredPart::ExplanationBar:
        return visit(look.explanation.background.from, look.explanation.background.to);
    case ColoredPart::ExplanationText:
        return visit(look.explanation.text);
    case ColoredPart::Message:
        return visit(look.message.background.from, look.message.background.to);
    case ColoredPart::Border:
        return visit(look.menu.border.color, look.menu.lines.color);
    }
}

void useColors(Look &look, const uint32_t (&colors)[coloredPartCount]) {
    for (int32_t part = 0; part < coloredPartCount; part++) {
        if (const uint32_t color = colors[part]; color != noColor) {
            visitColors(look, static_cast<ColoredPart>(part), [color](auto &...fields) { ((fields = color), ...); });
        }
    }
    if (const uint32_t message = colors[static_cast<int32_t>(ColoredPart::Message)]; message != noColor) {
        look.message.text = isBright(message) ? black : white;
    }
}

/* `place` is that in fontNames, which start with the font of the theme. */
template <typename... Styles> void useFont(int32_t place, Styles &...styles) {
    if (place > 0) {
        ((styles.font = static_cast<TextFont>(place - 1)), ...);
    }
}

/* A number below 0 leaves it to the theme. */
int32_t chosenOr(int32_t chosen, int32_t ofTheme) {
    return chosen >= 0 ? chosen : ofTheme;
}

} // namespace

Look lookOf(const Theme &theme) {
    Look look = lookOfTheme(theme.accent);
    useColors(look, theme.colors);
    useFont(theme.titleFont, look.title.bar.style, look.card.title.style, look.wheel.titleStyle);
    useFont(theme.rowFont, look.rows.style, look.heading.style, look.buttonHints.style, look.explanation.style,
            look.message.style, look.problem.style, look.wheel.style, look.wheel.middle.style, look.card.bars.style,
            look.colorPicker.style);
    look.header.height = headerHeightOf(theme);
    look.rows.height = rowHeightOf(theme);
    look.menu.background.opacity = chosenOr(theme.backgroundOpacity, look.menu.background.opacity);
    look.menu.radius = radiusOf(theme);
    look.menu.border.width = chosenOr(theme.border, look.menu.border.width);
    look.menu.lines.width = chosenOr(theme.innerLines, look.menu.lines.width);
    return look;
}

uint32_t colorOf(const Theme &theme, ColoredPart part) {
    const Look look = lookOf(theme);
    uint32_t color = noColor;
    visitColors(look, part, [&color](uint32_t first, auto... /*others*/) { color = first; });
    return color;
}

int32_t headerHeightOf(const Theme &theme) {
    return theme.header > layout::header.min ? theme.header : lookOfTheme(theme.accent).header.height;
}

int32_t rowHeightOf(const Theme &theme) {
    return theme.row > layout::row.min ? theme.row : lookOfTheme(theme.accent).rows.height;
}

int32_t radiusOf(const Theme &theme) {
    return chosenOr(theme.radius, lookOfTheme(theme.accent).menu.radius);
}

} // namespace ol
