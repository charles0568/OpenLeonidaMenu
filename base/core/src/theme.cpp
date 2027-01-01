#include "ol/theme.hpp"

#include "core/color_picker.hpp"
#include "core/controls.hpp"
#include "core/language.hpp"
#include "core/themes.hpp"
#include "ol/input.hpp"
#include "ol/keyboard.hpp"
#include "ol/menu.hpp"
#include "ol/overlay.hpp"

namespace ol {

namespace {

struct OpenButton {
    uint32_t button;
    const char *help; /* the game's icon for it, in help texts */
};

/* In the order of openLeftNames and openRightNames. */
constexpr OpenButton leftButtons[] = {
    {.button = buttons::padRight, .help = "~INPUT_SCRIPT_PAD_RIGHT~"},
    {.button = buttons::padLeft, .help = "~INPUT_SCRIPT_PAD_LEFT~"},
    {.button = buttons::padUp, .help = "~INPUT_SCRIPT_PAD_UP~"},
    {.button = buttons::padDown, .help = "~INPUT_SCRIPT_PAD_DOWN~"},
    {.button = buttons::l1, .help = "~INPUT_SCRIPT_LB~"},
    {.button = buttons::l2, .help = "~INPUT_SCRIPT_LT~"},
    {.button = buttons::l3, .help = "~INPUT_SCRIPT_LS~"},
};

constexpr OpenButton rightButtons[] = {
    {.button = buttons::r3, .help = "~INPUT_SCRIPT_RS~"},
    {.button = buttons::r1, .help = "~INPUT_SCRIPT_RB~"},
    {.button = buttons::r2, .help = "~INPUT_SCRIPT_RT~"},
    {.button = buttons::square, .help = "~INPUT_SCRIPT_RLEFT~"},
    {.button = buttons::triangle, .help = "~INPUT_SCRIPT_RUP~"},
};

} // namespace

Config config;

const char *const openLeftNames[] = {
    "D-pad Right", "D-pad Left", "D-pad Up", "D-pad Down", "L1", "L2", "L3", nullptr,
};
const char *const openRightNames[] = {"R3", "R1", "R2", "Square", "Triangle", nullptr};
const char *const menuStyleNames[] = {"Classic", "Categories", nullptr};
const char *const anchorNames[] = {"Right", "Centre", "Left", nullptr};
const char *const hintPlaceNames[] = {"Off", "In the menu", "Bottom of screen", nullptr};

static_assert(count(openLeftNames) == count(leftButtons) + 1, "every button needs a name");
static_assert(count(openRightNames) == count(rightButtons) + 1, "every button needs a name");

namespace {

constexpr Setting settings[] = {
    {"open_left", config.openLeft, openLeftNames, 0},
    {"open_right", config.openRight, openRightNames, 0},
    {"search_r3", config.search, true},
    {"other_programs", config.otherPrograms, false},
    {"external_input", config.externalInput, false},
    {"update_check", config.updateCheck, true},
    {"theme", config.theme.accent, themeText},
    {"menu_style", config.theme.style, menuStyleNames, 0},
    {"menu_scale", config.theme.scale, layout::scale},
    {"menu_width", config.theme.width, layout::width},
    {"max_options", config.theme.rows, layout::rows},
    {"height_of_header", config.theme.header, layout::header},
    {"height_of_rows", config.theme.row, layout::row},
    {"panel_corners", config.theme.radius, layout::radius},
    {"border", config.theme.border, layout::border},
    {"inner_lines", config.theme.innerLines, layout::border},
    {"anchor", config.theme.anchor, anchorNames, static_cast<int32_t>(Anchor::Right)},
    {"offset_x", config.theme.offsetX, layout::offsetX},
    {"offset_y", config.theme.offsetY, layout::offsetY},
    {"color_title_bar", config.theme.colors[0]},
    {"color_title_text", config.theme.colors[1]},
    {"color_selection_left", config.theme.colors[2]},
    {"color_selection_right", config.theme.colors[3]},
    {"color_selection_mark", config.theme.colors[4]},
    {"color_selected_text", config.theme.colors[5]},
    {"color_selected_values", config.theme.colors[6]},
    {"color_selected_controls", config.theme.colors[7]},
    {"color_background", config.theme.colors[8]},
    {"color_options", config.theme.colors[9]},
    {"color_values", config.theme.colors[10]},
    {"color_controls", config.theme.colors[11]},
    {"color_icons", config.theme.colors[12]},
    {"color_headings", config.theme.colors[13]},
    {"color_heading_lines", config.theme.colors[14]},
    {"color_quiet_text", config.theme.colors[15]},
    {"color_button_bar", config.theme.colors[16]},
    {"color_button_text", config.theme.colors[17]},
    {"color_explanation_bar", config.theme.colors[18]},
    {"color_explanation_text", config.theme.colors[19]},
    {"color_message", config.theme.colors[20]},
    {"color_border", config.theme.colors[21]},
    {"panel_opacity", config.theme.backgroundOpacity, layout::backgroundOpacity},
    {"titles_font", config.theme.titleFont, fontNames, 0},
    {"options_font", config.theme.rowFont, fontNames, 0},
    {"button_hints", config.theme.hints, hintPlaceNames, static_cast<int32_t>(HintPlace::InMenu)},
    {"show_header", config.theme.showsHeader, true},
    {"show_scrollbar", config.theme.showsScrollbar, true},
    {"show_icons", config.theme.showsIcons, true},
    {"show_pictures", config.theme.showsPictures, true},
    {"show_explanations", config.theme.showsExplanations, true},
    {"smooth_movement", config.theme.movesSmoothly, true},
    {"recent_colors", recentColors},
    {"language", chosenLanguage},
};

} // namespace

const List<const Setting> baseSettings = settings;

void resetLayout() {
    Theme &theme = config.theme;
    theme.style = static_cast<int32_t>(MenuStyle::Classic);
    theme.scale = layout::scale.initial;
    theme.width = layout::width.initial;
    theme.rows = layout::rows.initial;
    theme.header = layout::header.initial;
    theme.row = layout::row.initial;
    theme.radius = layout::radius.initial;
    theme.border = layout::border.initial;
    theme.innerLines = layout::border.initial;
    theme.anchor = static_cast<int32_t>(Anchor::Right);
    theme.offsetX = layout::offsetX.initial;
    theme.offsetY = layout::offsetY.initial;
    theme.hints = static_cast<int32_t>(HintPlace::InMenu);
    theme.showsHeader = true;
    theme.showsScrollbar = true;
    theme.showsIcons = true;
    theme.showsPictures = true;
    theme.showsExplanations = true;
    theme.movesSmoothly = true;
}

void resetColorsAndFonts() {
    for (uint32_t &color : config.theme.colors) {
        color = noColor;
    }
    config.theme.backgroundOpacity = layout::backgroundOpacity.initial;
    config.theme.titleFont = 0;
    config.theme.rowFont = 0;
}

void orOfTheme(TextWriter &out, const Item &item) {
    const auto &[value, range, unit] = item.number();
    if (*value == range->min) {
        out.write("Theme");
    } else {
        out.append(*value, MenuText{unit});
    }
}

uint32_t searchButton() {
    return config.search && areKnown(needs<typingNeeds>) ? buttons::r3 : 0;
}

uint32_t openComboButtons() {
    return leftButtons[config.openLeft].button | rightButtons[config.openRight].button;
}

void writeOpenComboHelp(TextWriter &out) {
    out.append(rightButtons[config.openRight].help, " + ", leftButtons[config.openLeft].help);
}

} // namespace ol
