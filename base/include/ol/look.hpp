#pragma once

#include "ol/overlay.hpp"
#include "ol/types.hpp"

/* Everything that a theme decides, in the order of its theme.toml. Colors are 0xRRGGBB, and sizes are on a stage of
 * 3840 by 2160 at a scale of 100%. All fields have four bytes, so that there is nothing between them. */

namespace ol {

/* Where a gradient goes from its first color. */
enum class Direction : int32_t { Right, Down };

/* What is behind something: one color twice, or a gradient. */
struct Fill {
    uint32_t from;
    uint32_t to;
    Direction direction;
    int32_t opacity; /* percent */

    [[nodiscard]] constexpr bool isPlain() const { return from == to; }
};

struct Line {
    uint32_t color;
    int32_t width; /* 0 for none */
};

struct TextStyle {
    TextFont font;
    int32_t size;
};

/* A text with something behind it. */
struct TextBarLook {
    Fill background;
    uint32_t text;
    TextStyle style;
};

/* The picture at the top. */
struct HeaderLook {
    int32_t height;
    Align align; /* the side that stays when the panel is narrower than the picture */
};

struct MenuLook {
    Fill background;
    int32_t gameBrightness; /* percent, of the blurred game behind it */
    int32_t radius;         /* of the corners */
    Line border;
    Line lines; /* under the header and above the button hints */
};

struct TitleLook {
    TextBarLook bar;
    uint32_t counter;      /* which row of how many */
    uint32_t previousPage; /* and the arrow behind it */
};

struct SwitchLook {
    Fill background;
    uint32_t border;
    uint32_t knob;
};

struct SliderLook {
    uint32_t filled;
    uint32_t empty;
    uint32_t knob;
};

/* The colors of what is on a row. */
struct RowLook {
    uint32_t text;
    uint32_t value;
    uint32_t counter; /* which choice of how many */
    uint32_t arrow;
    uint32_t icon; /* that has no color of its own */
    uint32_t changedDot;
    uint32_t disabled;
    uint32_t sampleBorder;
    uint32_t circle; /* after a press */
    uint32_t checkmark;
    SwitchLook switchOn;
    SwitchLook switchOff;
    SliderLook slider;
};

/* The shapes that all rows have. */
struct RowShape {
    int32_t height;
    TextStyle style;
    int32_t switchRadius;
    int32_t sliderRadius;
    int32_t sliderKnob; /* its width */
};

/* The bar behind the selected row. */
struct SelectionLook {
    Fill background;
    int32_t radius;
    int32_t margin; /* at both sides */
    Line edge;      /* at its left end */
    uint32_t flash; /* when the row is used */
    int32_t flashStrength;
};

struct HeadingLook {
    uint32_t text;
    TextStyle style;
    Line lines; /* at both sides of the text */
};

struct ScrollbarLook {
    uint32_t bar;
    Fill background;
    int32_t radius;
};

/* The bars under a picture, each below its name and value. */
struct CardBarsLook {
    uint32_t text;
    uint32_t value;
    TextStyle style;
    uint32_t filled;
    uint32_t empty;
    int32_t radius;
};

/* The picture beside the menu. */
struct CardLook {
    Fill background;
    TextBarLook title;
    CardBarsLook bars;
};

/* The panel where the player picks a color. Its background is that of the menu, its title that of the card. */
struct ColorPickerLook {
    uint32_t marker;
    uint32_t markerEdge; /* on both sides of it, so that it is seen on any color */
    uint32_t border;     /* around the field, the bar and the samples */
    uint32_t text;
    uint32_t value;
    TextStyle style;
    int32_t radius;
};

struct SliceLook {
    Fill background;
    uint32_t text;
    uint32_t state; /* on or off */
    uint32_t disabled;
    uint32_t icon;
};

struct WheelLook {
    TextStyle style;
    SliceLook slice;
    SliceLook selectedSlice;
    uint32_t switchedOn; /* the edge of a slice whose switch is on */
    uint32_t page;
    TextBarLook middle;
    uint32_t title;
    TextStyle titleStyle;
};

struct Look {
    HeaderLook header;
    MenuLook menu;
    TitleLook title;
    RowShape rows;
    RowLook row;
    RowLook selectedRow;
    SelectionLook selection;
    HeadingLook heading;
    ScrollbarLook scrollbar;
    TextBarLook buttonHints;
    TextBarLook explanation;
    TextBarLook message;
    TextBarLook problem;
    CardLook card;
    ColorPickerLook colorPicker;
    WheelLook wheel;
};

} // namespace ol
