#pragma once

#include "ol/look.hpp"
#include "ol/types.hpp"

/* The look of the menu and the buttons that open it. Pages may change `config` directly: the menu
 * follows it every frame, and it is saved with the other settings. */

namespace ol {

class Item;
class TextWriter;

/* The side of the screen the menu is on, in the order of anchorNames. */
enum class Anchor : int32_t { Right, Centre, Left };

/* How the menu is arranged, in the order of menuStyleNames. */
enum class MenuStyle : int32_t {
    Classic,    /* one panel, which starts with the first page */
    Categories, /* the first page stays beside the others, and L1 and R1 choose from it */
};

/* Where the line is that tells what the buttons do, in the order of hintPlaceNames. */
enum class HintPlace : int32_t { Off, InMenu, ScreenBottom };

/* What the player can give a color of their own. Much of what a theme decides follows one of these. */
enum class ColoredPart : int32_t {
    TitleBar,
    TitleText,
    SelectionLeft, /* the bar of the selected row runs from one color to another */
    SelectionRight,
    SelectionMark, /* the short edge at its left end */
    SelectedText,
    SelectedValues,
    SelectedControls,
    Background,
    RowText,
    ValueText, /* and the arrows */
    Controls,  /* switches, sliders and the scroll bar */
    Icons,     /* that have no color of their own */
    HeadingText,
    HeadingLines,
    QuietText, /* what matters less, such as rows that are disabled */
    ButtonBar,
    ButtonText,
    ExplanationBar,
    ExplanationText,
    Message,
    Border, /* and the lines inside the menu */
};

inline constexpr int32_t coloredPartCount = static_cast<int32_t>(ColoredPart::Border) + 1;

/* For a menu, in the same order. */
inline constexpr const char *const coloredPartNames[] = {
    "Title bar",
    "Title",
    "Selected row, left",
    "Selected row, right",
    "Selected row, edge",
    "Selected row: text",
    "Selected row: value",
    "Selected row: controls",
    "Background",
    "Options",
    "Values",
    "Controls",
    "Icons",
    "Headings",
    "Lines beside headings",
    "Disabled rows",
    "Button bar",
    "Button bar: text",
    "Explanation",
    "Explanation: text",
    "Messages",
    "Border and lines",
    nullptr,
};
static_assert(count(coloredPartNames) == coloredPartCount + 1, "every part needs a name");

/* Sizes are on a stage of 3840 by 2160, at a scale of 100%. */
struct Theme {
    int32_t style; /* index into menuStyleNames */
    int32_t scale; /* percent */
    int32_t width;
    int32_t rows;   /* most rows shown at once */
    int32_t header; /* its height, or the lowest number for that of the theme, like the one below */
    int32_t row;
    int32_t radius;     /* below 0 for that of the theme, like the two below */
    int32_t border;     /* how thick the edge of the menu is, 0 for none */
    int32_t innerLines; /* and the lines under the header and above the button hints */
    int32_t anchor;     /* index into anchorNames */
    int32_t offsetX;
    int32_t offsetY;
    int32_t accent;                    /* index into themeNames */
    uint32_t colors[coloredPartCount]; /* by ColoredPart, or noColor for the one of the theme */
    int32_t backgroundOpacity;         /* percent, or below 0 for that of the theme */
    int32_t titleFont;                 /* index into fontNames, which starts with that of the theme */
    int32_t rowFont;
    int32_t hints; /* index into hintPlaceNames */
    bool showsHeader;
    bool showsScrollbar;
    bool showsIcons;        /* on the rows */
    bool showsPictures;     /* beside the menu */
    bool showsExplanations; /* of the selected row, under the menu */
    bool movesSmoothly;     /* or jumps from one state to the next */
};

struct Config {
    int32_t openLeft;   /* index into openLeftNames */
    int32_t openRight;  /* index into openRightNames */
    bool search;        /* on the shown page, with R3 */
    bool otherPrograms; /* on the local network may use the menu, over HTTP */
    bool externalInput; /* a program on the local network may be a controller; not a part of the HTTP API */
    bool updateCheck;   /* the loader asks for the newest version, when loaded or when this is switched on */
    Theme theme;
};

extern Config config;

inline constexpr int32_t mostRows = 19;

/* The ranges of the numbers in Theme, with the normal look as initial values. */
namespace layout {

inline constexpr IntRange scale = {.min = 80, .max = 150, .step = 5, .initial = 115};
inline constexpr IntRange width = {.min = 560, .max = 1000, .step = 20, .initial = 700};
inline constexpr IntRange rows = {.min = 6, .max = mostRows, .step = 1, .initial = mostRows};
inline constexpr IntRange header = {.min = 60, .max = 300, .step = 10, .initial = 60};
inline constexpr IntRange row = {.min = 42, .max = 80, .step = 2, .initial = 42};
inline constexpr IntRange radius = {.min = -2, .max = 40, .step = 2, .initial = -2};
inline constexpr IntRange border = {.min = -1, .max = 8, .step = 1, .initial = -1};
inline constexpr IntRange offsetX = {.min = -1600, .max = 1600, .step = 20, .initial = 0};
inline constexpr IntRange offsetY = {.min = -260, .max = 1200, .step = 10, .initial = 0};
inline constexpr IntRange backgroundOpacity = {.min = -5, .max = 100, .step = 5, .initial = -5};

} // namespace layout

/* For choice items. */
extern const char *const menuStyleNames[];
extern const char *const anchorNames[];
extern const char *const hintPlaceNames[];
extern const char *const fontNames[];
extern const char *const openLeftNames[];
extern const char *const openRightNames[];

/* Sizes, position and what is shown, without the colors and buttons. */
void resetLayout();

/* Back to those of the theme. */
void resetColorsAndFonts();

/* How the menu looks now: what the player chose, or else what the theme says. */
Look lookOf(const Theme &theme);
uint32_t colorOf(const Theme &theme, ColoredPart part);
int32_t headerHeightOf(const Theme &theme);
int32_t rowHeightOf(const Theme &theme);
int32_t radiusOf(const Theme &theme);

/* For Number(...).shows(): "Theme" in place of the lowest number, for those that leave it to the theme. */
void orOfTheme(TextWriter &out, const Item &item);

struct BuiltInTheme {
    const char *name = nullptr;
    Look look = {};
};

/* The themes that come with the menu, from the folders in menu/themes/. The first one is the default. */
extern const List<const BuiltInTheme> builtInThemes;

/* For the choice of a theme: the built-in ones, and then those that the player put on the console. The list only
 * changes when the menu starts. */
extern const char *themeNames[];

} // namespace ol
