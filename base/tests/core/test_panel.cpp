#include "check.hpp"
#include "game.hpp"

#include "core/panel.hpp"
#include "ol/menu.hpp"

using namespace ol;

namespace {

constexpr float lowest = 2052.0F; /* of the game's safe area */

Panel panelWith(int32_t rows) {
    return {config.theme, rows};
}

constexpr float rowsGap = 7.0F; /* above the first and under the last */

Card card(int32_t bars = 0) {
    return {config.theme, panelWith(5), bars};
}

bool isInSafeArea(const Box &box) {
    return box.x >= 192.0F && box.right() <= 3648.0F && box.y >= 108.0F && box.bottom() <= lowest;
}

} // namespace

TEST(defaultPlace) {
    test::startWithoutHud();
    const Panel panel = panelWith(17);
    CHECK_EQUAL(panel.frame.x, 2804.0F);
    CHECK_EQUAL(panel.frame.y, 367.0F);
    CHECK_EQUAL(panel.frame.width, 805.0F);
    CHECK_EQUAL(panel.frame.height, 218.0F + (18.0F * 64.0F) + (2.0F * rowsGap) + 69.0F);
    CHECK_EQUAL(panel.header.height, 218.0F);
    CHECK_EQUAL(panel.firstRow.height, 64.0F);
    CHECK_EQUAL(panel.firstRow.y, panel.titleBar.bottom() + rowsGap);
    CHECK_EQUAL(panel.hints.height, 69.0F);
    CHECK_EQUAL(panel.hints.bottom(), panel.frame.bottom());
    CHECK_EQUAL(panel.row(17).y + rowsGap, panel.hints.y);
    CHECK_EQUAL(panel.content, panel.scale);
    CHECK_EQUAL(Panel::fittingRows(config.theme), 19);
}

TEST(anchors) {
    test::startWithoutHud();
    config.theme.anchor = static_cast<int32_t>(Anchor::Left);
    CHECK_EQUAL(panelWith(5).frame.x, 231.0F);
    config.theme.anchor = static_cast<int32_t>(Anchor::Centre);
    CHECK_EQUAL(panelWith(5).frame.x, 1517.0F);
}

TEST(cardStandsBesideTheMenu) {
    test::startWithoutHud();
    CHECK_EQUAL(card().frame.width, 598.0F);
    CHECK_EQUAL(card().frame.right(), 2804.0F - 48.0F);
    CHECK_EQUAL(card().frame.y, 367.0F);
    CHECK_EQUAL(card().picture.height, 299.0F);
    CHECK_EQUAL(card().caption.bottom(), card().frame.bottom());

    config.theme.anchor = static_cast<int32_t>(Anchor::Left);
    CHECK_EQUAL(card().frame.x, 231.0F + 805.0F + 48.0F);

    config.theme.offsetY = 1200;
    config.theme.scale = 150;
    CHECK(card().frame.bottom() <= lowest);
}

TEST(theBarsOfACardStandBetweenItsPictureAndItsCaption) {
    test::startWithoutHud();
    const Card plain = card();
    const Card withBars = card(4);
    CHECK_EQUAL(plain.bars.height, 0.0F);
    CHECK_EQUAL(withBars.picture.y, plain.picture.y);
    CHECK_EQUAL(withBars.bars.y, withBars.picture.bottom());
    CHECK_EQUAL(withBars.caption.y, withBars.bars.bottom());
    CHECK_EQUAL(withBars.caption.bottom(), withBars.frame.bottom());
    for (int32_t i = 0; i < 4; i++) {
        CHECK_EQUAL(withBars.bar(i).y, withBars.barText(i).bottom());
        CHECK(withBars.bar(i).x > withBars.frame.x && withBars.bar(i).right() < withBars.frame.right());
        CHECK(withBars.bar(i).bottom() < (i < 3 ? withBars.barText(i + 1).y + 0.01F : withBars.caption.y));
    }
}

TEST(aCardNeverLeavesTheScreen) {
    test::startWithoutHud();
    Theme &theme = config.theme;
    for (const MenuStyle style : {MenuStyle::Classic, MenuStyle::Categories}) {
        for (const Anchor anchor : {Anchor::Left, Anchor::Centre, Anchor::Right}) {
            for (const int32_t width : {layout::width.min, layout::width.initial, layout::width.max}) {
                for (const int32_t scale : {layout::scale.min, layout::scale.initial, layout::scale.max}) {
                    for (const int32_t offset : {-1500, 0, 1500}) {
                        theme.style = static_cast<int32_t>(style);
                        theme.anchor = static_cast<int32_t>(anchor);
                        theme.width = width;
                        theme.scale = scale;
                        theme.offsetX = offset;
                        theme.offsetY = offset;
                        fitOffsets(theme);
                        const Panel panel = panelWith(5);
                        const Box frame = card(PictureFacts::mostBars).frame;
                        CHECK(isInSafeArea(frame));
                        CHECK(frame.right() < panel.left || frame.x > panel.frame.right());
                        CHECK(frame.width >= 400.0F || scale < 100);
                    }
                }
            }
        }
    }
}

TEST(rowsFitTheScreen) {
    test::startWithoutHud();
    config.theme.scale = 150;
    const int32_t rows = Panel::fittingRows(config.theme);
    CHECK(rows < 19);
    const Panel panel = panelWith(rows);
    CHECK(panel.frame.bottom() <= lowest);
    CHECK(panel.frame.bottom() + panel.firstRow.height > lowest);

    config.theme.rows = 6;
    CHECK_EQUAL(Panel::fittingRows(config.theme), 6);
}

TEST(lowRowsShrinkTheText) {
    test::startWithoutHud();
    config.theme.row = 44;
    CHECK(panelWith(5).content < panelWith(5).scale);
}

TEST(offsetsStopAtTheEdge) {
    test::startWithoutHud();
    config.theme.offsetX = 1600;
    fitOffsets(config.theme);
    CHECK_EQUAL(config.theme.offsetX, 39);
    CHECK_EQUAL(panelWith(5).frame.right(), 3648.0F);
    config.theme.offsetY = -260;
    fitOffsets(config.theme);
    CHECK_EQUAL(config.theme.offsetY, -259);

    resetLayout();
    CHECK_EQUAL(config.theme.offsetX, 0);
    CHECK_EQUAL(config.theme.offsetY, 0);
}

TEST(partsThatAreSwitchedOffTakeNoRoom) {
    test::startWithoutHud();
    const Panel whole = panelWith(5);
    config.theme.showsHeader = false;
    config.theme.hints = static_cast<int32_t>(HintPlace::Off);
    const Panel panel = panelWith(5);
    CHECK_EQUAL(panel.titleBar.y, panel.frame.y);
    CHECK_EQUAL(panel.row(4).bottom() + rowsGap, panel.frame.bottom());
    CHECK_EQUAL(panel.frame.height, whole.frame.height - whole.header.height - whole.hints.height);
    CHECK_EQUAL(card().caption.height, 75.0F);
}

TEST(hintsCanBeAtTheBottomOfTheScreen) {
    test::startWithoutHud();
    config.theme.hints = static_cast<int32_t>(HintPlace::ScreenBottom);
    const Panel panel = panelWith(5);
    CHECK_EQUAL(panel.hints.y, lowest);
    CHECK_EQUAL(panel.row(4).bottom() + rowsGap, panel.frame.bottom());
}

TEST(aNumberOfTheThemeCanBeReplaced) {
    test::startWithoutHud();
    CHECK_EQUAL(panelWith(5).radius, 17.0F);
    config.theme.radius = 0;
    CHECK_EQUAL(panelWith(5).radius, 0.0F);
    config.theme.header = 100;
    CHECK_EQUAL(panelWith(5).header.height, 115.0F);
    resetLayout();
    CHECK_EQUAL(panelWith(5).radius, 17.0F);
    CHECK_EQUAL(panelWith(5).header.height, 218.0F);
}

TEST(aNarrowMenuHasALowerPicture) {
    test::startWithoutHud();
    config.theme.width = layout::width.max;
    CHECK_EQUAL(panelWith(5).header.height, 218.0F);
    config.theme.width = layout::width.min; /* 80 % of the usual one */
    CHECK_EQUAL(panelWith(5).header.height, 175.0F);
}

TEST(theSelectedRowMayHaveRoundEnds) {
    OwnTheme pill = test::ownTheme("Pill");
    pill.look.selection.radius = 40;
    pill.look.selection.margin = 7;
    test::start("theme=themes/Pill\n", {&pill, 1});
    const Panel panel = panelWith(5);
    const Box bar = panel.selectionAt(2.0F);
    CHECK_EQUAL(panel.selectionRadius, bar.height * 0.5F);
    CHECK(bar.x > panel.row(2).x && bar.right() < panel.row(2).right());
    CHECK(bar.y > panel.row(2).y && bar.bottom() < panel.row(2).bottom());

    config.theme.accent = 0;
    CHECK_EQUAL(panelWith(5).selectionRadius, 0.0F);
    CHECK_EQUAL(panelWith(5).selectionAt(2.0F).y, panelWith(5).row(2).y);
}

TEST(theCategoriesStandLeftOfThePage) {
    test::startWithoutHud();
    const Panel classic = panelWith(5);
    CHECK_EQUAL(classic.left, classic.frame.x);

    config.theme.style = static_cast<int32_t>(MenuStyle::Categories);
    const Panel page = panelWith(5);
    const Panel categories = Panel::ofCategories(config.theme, page, 14);
    CHECK_EQUAL(page.frame.x, classic.frame.x);
    CHECK_EQUAL(categories.frame.x, page.left);
    CHECK(categories.frame.right() < page.frame.x);
    CHECK_EQUAL(page.titleBar.y, page.frame.y);
    CHECK_EQUAL(page.frame.y, categories.frame.y);
    CHECK_EQUAL(categories.frame.y, classic.frame.y);
    CHECK_EQUAL(categories.row(13).bottom() + rowsGap, categories.frame.bottom());
    CHECK_EQUAL(card().frame.right(), page.left - 48.0F);

    config.theme.anchor = static_cast<int32_t>(Anchor::Left);
    CHECK_EQUAL(panelWith(5).left, 231.0F);
    CHECK_EQUAL(card().frame.x, panelWith(5).frame.right() + 48.0F);

    config.theme.scale = 150;
    config.theme.width = 1000;
    config.theme.offsetX = 1600;
    fitOffsets(config.theme);
    CHECK_EQUAL(panelWith(5).frame.right(), 3648.0F);
}

TEST(aPageIsNeverHigherThanTheCategories) {
    test::startWithoutHud();
    config.theme.style = static_cast<int32_t>(MenuStyle::Categories);
    for (const bool hasPicture : {true, false}) {
        config.theme.showsHeader = hasPicture;
        for (int32_t rows = 3; rows <= mostRows; rows++) {
            const Panel page = panelWith(Panel::rowsBeside(config.theme, rows));
            const Panel categories = Panel::ofCategories(config.theme, page, rows);
            CHECK(page.frame.bottom() <= categories.frame.bottom());
            CHECK(page.rowCount == mostRows || page.frame.bottom() + page.firstRow.height > categories.frame.bottom());
        }
    }
}

TEST(hintsAreBelowThePageBesideTheCategories) {
    test::startWithoutHud();
    config.theme.style = static_cast<int32_t>(MenuStyle::Categories);
    CHECK_EQUAL(panelWith(5).hints.y, panelWith(5).row(4).bottom() + rowsGap);
    CHECK_EQUAL(panelWith(5).hints.bottom(), panelWith(5).frame.bottom());

    config.theme.hints = static_cast<int32_t>(HintPlace::Off);
    CHECK_EQUAL(panelWith(5).row(4).bottom() + rowsGap, panelWith(5).frame.bottom());
}
