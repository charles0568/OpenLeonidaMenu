#include "core/panel.hpp"

#include "core/themes.hpp"

namespace ol {

namespace {

/* The game's safe area. */
constexpr int32_t safeLeft = 192;
constexpr int32_t safeRight = 3648;
constexpr int32_t safeTop = 108;
constexpr int32_t safeBottom = 2052;

/* Panel edges at zero offset. */
constexpr int32_t anchorLeft = 231;
constexpr int32_t anchorRight = 3609;
constexpr int32_t anchorTop = 367;

constexpr int32_t hintsHeight = 60;
constexpr int32_t lastRowGap = 6;       /* under it, about as wide as beside the selected row */
constexpr int32_t captionHeight = 65;   /* of the card */
constexpr float stripGap = 8.0F;        /* between the panel and what stands above or under it */
constexpr int32_t categoriesShare = 60; /* percent of the width of the page */
constexpr int32_t categoriesGap = 14;
constexpr int32_t cardWidth = 520;
constexpr int32_t cardGap = 42;
constexpr int32_t fullRow = 56; /* lowest row that fits text and icons at full size */

/* Rounds halves down, so the default header is exactly as high as its image. */
int32_t scaled(const Theme &theme, int32_t size) {
    return ((size * theme.scale) + 49) / 100;
}

/* 0 for one that is switched off. In a narrow menu it is lower, so that as much of the picture is seen as usual. */
int32_t headerOf(const Theme &theme) {
    constexpr int32_t usual = layout::width.initial;
    const int32_t width = theme.width < usual ? theme.width : usual;
    return theme.showsHeader ? scaled(theme, headerHeightOf(theme) * width / usual) : 0;
}

int32_t hintsOf(const Theme &theme) {
    return theme.hints == static_cast<int32_t>(HintPlace::InMenu) ? scaled(theme, hintsHeight) : 0;
}

/* What follows the last row of the page. */
int32_t pageEndOf(const Theme &theme) {
    return scaled(theme, lastRowGap) + hintsOf(theme);
}

bool hasCategories(const Theme &theme) {
    return theme.style == static_cast<int32_t>(MenuStyle::Categories);
}

/* Beside the categories, which have the picture, the page starts with its title bar. */
int32_t pageHeaderOf(const Theme &theme) {
    return hasCategories(theme) ? 0 : headerOf(theme);
}

/* Of the title, the rows and what else there is. */
int32_t heightOf(const Theme &theme, int32_t rowCount, int32_t others) {
    return ((rowCount + 1) * scaled(theme, rowHeightOf(theme))) + others;
}

int32_t pageHeight(const Theme &theme, int32_t rowCount) {
    return heightOf(theme, rowCount, pageHeaderOf(theme) + pageEndOf(theme));
}

int32_t categoriesHeight(const Theme &theme, int32_t rowCount) {
    return heightOf(theme, rowCount, headerOf(theme) + scaled(theme, lastRowGap));
}

/* Of the higher one of the two panels. */
int32_t menuHeight(const Theme &theme, int32_t rowCount) {
    const int32_t page = pageHeight(theme, rowCount);
    const int32_t categories = hasCategories(theme) ? categoriesHeight(theme, rowCount) : 0;
    return page > categories ? page : categories;
}

int32_t categoriesWidth(const Theme &theme) {
    return scaled(theme, theme.width * categoriesShare / 100);
}

/* From the left edge of the menu to the page. */
int32_t besidePage(const Theme &theme) {
    return hasCategories(theme) ? categoriesWidth(theme) + scaled(theme, categoriesGap) : 0;
}

int32_t menuWidth(const Theme &theme) {
    return besidePage(theme) + scaled(theme, theme.width);
}

/* Of the left edge of the menu. */
int32_t anchorX(const Theme &theme) {
    const int32_t width = menuWidth(theme);
    switch (static_cast<Anchor>(theme.anchor)) {
    case Anchor::Left:
        return anchorLeft;
    case Anchor::Centre:
        return (static_cast<int32_t>(stageWidth) - width) / 2;
    default:
        return anchorRight - width;
    }
}

/* The part of a box below another one. */
Box below(const Box &box, float height) {
    return {.x = box.x, .y = box.bottom(), .width = box.width, .height = height};
}

} // namespace

int32_t Panel::fittingRows(const Theme &theme) {
    const int32_t wanted = anchorTop + theme.offsetY;
    const int32_t top = wanted < safeTop ? safeTop : wanted;
    const int32_t space = safeBottom - top - menuHeight(theme, 0);
    return clamp(space / scaled(theme, rowHeightOf(theme)), 1, theme.rows);
}

int32_t Panel::rowsBeside(const Theme &theme, int32_t categoryRows) {
    const int32_t space = categoriesHeight(theme, categoryRows) - pageHeight(theme, 0);
    return clamp(space / scaled(theme, rowHeightOf(theme)), 1, mostRows);
}

/* It is put where at least one row fits. fittingRows() keeps the others on the screen. */
Panel::Panel(const Theme &theme, int32_t rowCount)
    : radius(static_cast<float>(scaled(theme, radiusOf(theme)))), scale(static_cast<float>(theme.scale) / 100.0F),
      content(scale), rowCount(rowCount) {
    left = static_cast<float>(clamp(anchorX(theme) + theme.offsetX, safeLeft, safeRight - menuWidth(theme)));
    frame = {
        .x = left + static_cast<float>(besidePage(theme)),
        .y = static_cast<float>(clamp(anchorTop + theme.offsetY, safeTop, safeBottom - menuHeight(theme, 1))),
        .width = static_cast<float>(scaled(theme, theme.width)),
        .height = static_cast<float>(pageHeight(theme, rowCount)),
    };
    divide(theme, pageHeaderOf(theme));
    const auto hintsSize = static_cast<float>(scaled(theme, hintsHeight));
    if (theme.hints == static_cast<int32_t>(HintPlace::ScreenBottom)) {
        hints = {
            .x = static_cast<float>(safeLeft),
            .y = static_cast<float>(safeBottom),
            .width = static_cast<float>(safeRight - safeLeft),
            .height = hintsSize,
        };
    } else {
        hints = {.x = frame.x, .y = frame.bottom() - hintsSize, .width = frame.width, .height = hintsSize};
    }
    if (const int32_t row = rowHeightOf(theme); row < fullRow) {
        content *= static_cast<float>(row) / static_cast<float>(fullRow);
    }
    const SelectionLook &selection = lookOfTheme(theme.accent).selection;
    selectionInset = scale * static_cast<float>(selection.margin);
    selectionRadius = clamp(scale * static_cast<float>(selection.radius), 0.0F, selectionAt(0.0F).height * 0.5F);
}

Panel Panel::ofCategories(const Theme &theme, const Panel &page, int32_t rowCount) {
    Panel panel = page;
    panel.rowCount = rowCount;
    panel.frame.x = page.left;
    panel.frame.width = static_cast<float>(categoriesWidth(theme));
    panel.frame.height = static_cast<float>(categoriesHeight(theme, rowCount));
    panel.divide(theme, headerOf(theme));
    return panel;
}

Box Panel::selectionAt(float place) const {
    constexpr float smaller = 0.3F; /* above and below, of what it is at the sides */
    const Box row = rowAt(place);
    return {
        .x = row.x + selectionInset,
        .y = row.y + (selectionInset * smaller),
        .width = row.width - (2.0F * selectionInset),
        .height = row.height - (2.0F * selectionInset * smaller),
    };
}

Box Panel::beside(const Theme &theme, const IntRange &widths) const {
    constexpr float middle = stageWidth * 0.5F;
    constexpr float halfOfCar = 160.0F;
    const auto least = static_cast<float>(scaled(theme, widths.min));
    if (hasCategories(theme)) {
        const auto whole = static_cast<float>(categoriesWidth(theme));
        const float free = left + whole - (middle + halfOfCar);
        const float width = left < middle + halfOfCar && free > 0.0F ? clamp(free, least, whole) : whole;
        return {.x = left + whole - width, .y = frame.y, .width = width};
    }
    const auto gap = static_cast<float>(scaled(theme, cardGap));
    const float leftEnd = left - gap;
    const float rightStart = frame.right() + gap;
    const float roomLeft = leftEnd - static_cast<float>(safeLeft);
    const float roomRight = static_cast<float>(safeRight) - rightStart;
    const bool isLeft = roomLeft >= roomRight;
    const float room = isLeft ? roomLeft : roomRight;
    const float free = isLeft ? leftEnd - (middle + halfOfCar) : (middle - halfOfCar) - rightStart;
    const float wanted = clamp(free, least, static_cast<float>(scaled(theme, widths.max)));
    const float width = wanted < room ? wanted : room;
    return {.x = isLeft ? leftEnd - width : rightStart, .y = frame.y, .width = width};
}

/* The highest strip decides, so that going to a row with a shorter text does not move it to the other side. */
Box Panel::strip(const Theme &theme, float height, float highest) const {
    const float gap = scale * stripGap;
    const bool hasHintsBelow = theme.hints == static_cast<int32_t>(HintPlace::ScreenBottom);
    const float lowest = static_cast<float>(safeBottom) - (hasHintsBelow ? gap : 0.0F);
    Box strip = {.x = frame.x, .y = frame.bottom() + gap, .width = frame.width, .height = height};
    if (strip.y + highest <= lowest) {
        return strip;
    }
    strip.y = frame.y - gap - height;
    if (frame.y - gap - highest < static_cast<float>(safeTop)) {
        strip.height = 0.0F;
    }
    return strip;
}

/* Puts the parts into the frame. */
void Panel::divide(const Theme &theme, int32_t headerHeight) {
    const auto rowHeight = static_cast<float>(scaled(theme, rowHeightOf(theme)));
    header = frame;
    header.height = static_cast<float>(headerHeight);
    titleBar = below(header, rowHeight);
    firstRow = below(titleBar, rowHeight);
}

/* It is right of a menu without enough room at its left, and narrower where there is not enough at both sides. */
Card::Card(const Theme &theme, const Panel &panel, int32_t barCount)
    : barThickness(panel.content * 8.0F), barMargin(panel.content * 13.7F) {
    constexpr float barSpace = 8.0F; /* between two of them, besides the texts */
    const auto textSize = static_cast<float>(lookOfTheme(theme.accent).card.bars.style.size);
    barHeight = (panel.content * ((textSize * textLineHeight) + barSpace)) + barThickness;

    const auto gap = static_cast<float>(scaled(theme, cardGap));
    const auto widest = static_cast<float>(scaled(theme, cardWidth));
    const float roomLeft = panel.left - gap - static_cast<float>(safeLeft);
    const float roomRight = static_cast<float>(safeRight) - panel.frame.right() - gap;
    const bool isLeft = roomLeft >= widest || (roomRight < widest && roomLeft > roomRight);
    const float room = isLeft ? roomLeft : roomRight;
    const float width = room < widest ? room : widest;

    const float pictureHeight = width * 0.5F;
    const float barsHeight = barCount > 0 ? (static_cast<float>(barCount) * barHeight) + barMargin : 0.0F;
    const auto captionSize = static_cast<float>(scaled(theme, captionHeight));
    const float height = panel.titleBar.height + pictureHeight + barsHeight + captionSize;
    const float lowest = static_cast<float>(safeBottom) - height;
    frame = {
        .x = isLeft ? panel.left - gap - width : panel.frame.right() + gap,
        .y = panel.frame.y < lowest ? panel.frame.y : lowest,
        .width = width,
        .height = height,
    };
    title = frame;
    title.height = panel.titleBar.height;
    picture = below(title, pictureHeight);
    bars = below(picture, barsHeight);
    caption = below(bars, captionSize);
}

Box Card::barText(int32_t index) const {
    return {
        .x = bars.x + barMargin,
        .y = bars.y + (static_cast<float>(index) * barHeight),
        .width = bars.width - (2.0F * barMargin),
        .height = barHeight - barThickness,
    };
}

Box Card::bar(int32_t index) const {
    return below(barText(index), barThickness);
}

Box onScreen(const Box &box) {
    const float lowest = static_cast<float>(safeBottom) - box.height;
    return box.moved(0.0F, box.y > lowest ? lowest - box.y : 0.0F);
}

Theme windowTheme(const Theme &theme, int32_t rowCount) {
    Theme window = theme;
    window.style = static_cast<int32_t>(MenuStyle::Classic);
    window.anchor = static_cast<int32_t>(Anchor::Centre);
    window.showsHeader = false;
    window.offsetX = 0;
    window.offsetY = ((static_cast<int32_t>(stageHeight) - menuHeight(window, rowCount)) / 2) - anchorTop;
    return window;
}

void fitOffsets(Theme &theme) {
    const Panel panel(theme, 1);
    theme.offsetX = static_cast<int32_t>(panel.left) - anchorX(theme);
    theme.offsetY = static_cast<int32_t>(panel.frame.y) - anchorTop;
}

} // namespace ol
