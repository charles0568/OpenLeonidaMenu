#pragma once

#include "ol/box.hpp"
#include "ol/theme.hpp"

/* Where the menu panel, the one with the categories and its parts go on the stage. */

namespace ol {

inline constexpr float textLineHeight = 1.45F; /* of a text, for its font size */

struct Panel {
    Box frame;
    Box header;
    Box titleBar;
    Box firstRow;
    Box hints;  /* what the buttons do: the last line of the menu, or of the screen */
    float left; /* edge of the whole menu, with the categories */
    float radius;
    float scale;   /* of paddings and lines */
    float content; /* of text and icons, which shrink to fit low rows */
    float selectionRadius = 0.0F;
    float selectionInset = 0.0F; /* of the bar of the selected row */
    int32_t rowCount;

    Panel(const Theme &theme, int32_t rowCount);

    /* The panel with the categories, left of the one with the page and level with its top. */
    static Panel ofCategories(const Theme &theme, const Panel &page, int32_t rowCount);

    [[nodiscard]] Box row(int32_t index) const { return rowAt(static_cast<float>(index)); }

    /* The same for a place between two rows. */
    [[nodiscard]] Box rowAt(float place) const { return firstRow.moved(0.0F, place * firstRow.height); }

    /* The bar of a selected row at such a place. */
    [[nodiscard]] Box selectionAt(float place) const;

    /* A strip as wide as the panel: under it, or above it when there is no room for the highest one.
     * Without room there either, its height is 0. */
    [[nodiscard]] Box strip(const Theme &theme, float height, float highest) const;

    /* Where another panel goes while the player looks at something in the middle of the screen, such as their car: in
     * the place of the categories, or else beside the menu and narrower where it would come too near to the middle.
     * `widths` are at a scale of 100%. It has no height yet. */
    [[nodiscard]] Box beside(const Theme &theme, const IntRange &widths) const;

    /* How many rows fit on the screen, up to the user's limit. */
    static int32_t fittingRows(const Theme &theme);

    /* How many rows a page may show without being higher than the panel with the categories. */
    static int32_t rowsBeside(const Theme &theme, int32_t categoryRows);

  private:
    void divide(const Theme &theme, int32_t headerHeight);
};

/* The card beside the menu: a title, a picture twice as wide as high, some bars, and a caption. */
struct Card {
    Box frame;
    Box title;
    Box picture;
    Box bars; /* all of them, with nothing in it when there are none */
    Box caption;
    float barHeight; /* with its text */
    float barThickness;
    float barMargin; /* around all of them */

    Card(const Theme &theme, const Panel &panel, int32_t barCount);

    /* The name of a bar, with its value at the other end, and below that the bar itself. */
    [[nodiscard]] Box barText(int32_t index) const;
    [[nodiscard]] Box bar(int32_t index) const;
};

/* The same box, moved up where it would end below the screen. */
Box onScreen(const Box &box);

/* The same look for a window with so many rows: alone in the middle of the screen, without the picture of the menu. */
Theme windowTheme(const Theme &theme, int32_t rowCount);

/* Pulls the offsets back to where the panel stops at the edge of the screen. */
void fitOffsets(Theme &theme);

} // namespace ol
