#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "core/themes.hpp"
#include "ol/overlay.hpp"
#include "ol/theme.hpp"

using namespace ol;

namespace {

/* The menu of the tests has three themes of its own. */
constexpr int32_t firstOwn = 3;

ThemeBox &box() {
    return test::game.host.shared->themes;
}

/* What the loader does. */
void answer(bool hasHeader) {
    box().answer = {
        .hasHeader = hasHeader ? 1U : 0U,
        .headerLines = ThemeBox::mostHeaderLines,
        .wanted = box().wanted,
    };
}

/* Changes a setting, so that the menu saves all of them. */
std::string savedSettings() {
    config.search = !config.search;
    test::openMenu();
    test::press(test::openCombo);
    return test::game.saved;
}

} // namespace

TEST(listsOwnThemesBehindTheOthers) {
    test::start();
    CHECK_EQUAL(Names(themeNames).size(), firstOwn);
    CHECK_EQUAL(themeNames[2], "Blue");

    const OwnTheme themes[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    test::start(nullptr, themes);
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
    CHECK_EQUAL(themeNames[firstOwn], "Beach");
    CHECK_EQUAL(themeNames[firstOwn + 1], "Night");
    CHECK_EQUAL(config.theme.accent, 0);
}

TEST(remembersAnOwnThemeByItsName) {
    const OwnTheme before[] = {test::ownTheme("Beach"), test::ownTheme("Night = 1")};
    const OwnTheme after[] = {test::ownTheme("Another"), test::ownTheme("Beach"), test::ownTheme("Night = 1")};
    test::start("theme=Blue\n", before);
    CHECK_EQUAL(config.theme.accent, 2);
    config.theme.accent = firstOwn + 1;
    const std::string saved = savedSettings();
    CHECK(saved.find("theme=themes/Night = 1\n") != std::string::npos);

    test::start(saved.c_str(), after);
    CHECK_EQUAL(config.theme.accent, firstOwn + 2);
    config.theme.accent = 1;
    CHECK(savedSettings().find("theme=Green\n") != std::string::npos);
}

TEST(keepsAChosenThemeThatIsGone) {
    const OwnTheme others[] = {test::ownTheme("Beach")};
    test::start("theme=themes/Night\n", others);
    CHECK_EQUAL(themeNames[config.theme.accent], "Night (missing)");
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0xFF0000U);
    CHECK_EQUAL(radiusOf(config.theme), 15);
    const std::string saved = savedSettings();
    CHECK(saved.find("theme=themes/Night\n") != std::string::npos);
    CHECK_EQUAL(box().wanted, 0U);

    /* It comes back with its folder. */
    const OwnTheme all[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    test::start(saved.c_str(), all);
    CHECK_EQUAL(themeNames[config.theme.accent], "Night");
    CHECK_EQUAL(Names(themeNames).size(), firstOwn + 2);
}

TEST(ignoresThemesThatCannotBe) {
    const OwnTheme themes[] = {test::ownTheme("Beach")};
    for (const char *settings : {"theme=3\n", "theme=Pink\n", "theme=Beach\n", "theme=themes/\n", "theme=\n"}) {
        test::start(settings, themes);
        CHECK_EQUAL(config.theme.accent, 0);
        CHECK_EQUAL(Names(themeNames).size(), firstOwn + 1);
    }
    test::start(("theme=themes/" + std::string(300, 'x') + "\n").c_str(), themes);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0xFF0000U);
}

TEST(whatThePlayerSetComesBeforeTheTheme) {
    OwnTheme themes[] = {test::ownTheme("Beach")};
    themes[0].look.title.bar.background.from = 0x112233;
    themes[0].look.menu.radius = 0;
    themes[0].look.menu.border.width = 3;
    themes[0].look.rows.height = 60;
    themes[0].look.title.bar.style.font = TextFont::Machine;
    test::start("theme=themes/Beach\n", themes);
    const Theme &theme = config.theme;
    CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBar), 0x112233U);
    CHECK_EQUAL(radiusOf(theme), 0);
    CHECK_EQUAL(rowHeightOf(theme), 60);
    CHECK_EQUAL(headerHeightOf(theme), 190);
    CHECK(__builtin_memcmp(&themes[0].look, &lookOfTheme(theme.accent), sizeof(Look)) == 0);

    config.theme.radius = 20;
    config.theme.border = 0;
    config.theme.innerLines = 4;
    config.theme.row = 44;
    config.theme.header = 100;
    config.theme.backgroundOpacity = 0;
    config.theme.titleFont = static_cast<int32_t>(TextFont::Condensed) + 1;
    config.theme.rowFont = static_cast<int32_t>(TextFont::Book) + 1;
    config.theme.colors[static_cast<int32_t>(ColoredPart::TitleBar)] = 0xABCDEF;
    const Look look = lookOf(theme);
    CHECK_EQUAL(look.menu.radius, 20);
    CHECK_EQUAL(look.menu.border.width, 0);
    CHECK_EQUAL(look.menu.lines.width, 4);
    CHECK_EQUAL(look.rows.height, 44);
    CHECK_EQUAL(look.header.height, 100);
    CHECK_EQUAL(look.menu.background.opacity, 0);
    CHECK(look.title.bar.style.font == TextFont::Condensed);
    CHECK(look.wheel.titleStyle.font == TextFont::Condensed);
    CHECK(look.explanation.style.font == TextFont::Book);
    CHECK_EQUAL(look.title.bar.background.to, 0xABCDEFU);
    CHECK_EQUAL(look.card.title.background.from, 0xABCDEFU);
    config.theme.accent = 1; /* it stays with another theme */
    CHECK_EQUAL(radiusOf(theme), 20);
    CHECK_EQUAL(colorOf(theme, ColoredPart::TitleBar), 0xABCDEFU);
    CHECK_EQUAL(colorOf(theme, ColoredPart::SelectionLeft), 0x00FF00U);
}

TEST(everyPartHasAColorOfItsOwn) {
    test::start();
    for (int32_t part = 0; part < coloredPartCount; part++) {
        config.theme.colors[part] = 0x010000U + static_cast<uint32_t>(part);
    }
    for (int32_t part = 0; part < coloredPartCount; part++) {
        CHECK_EQUAL(colorOf(config.theme, static_cast<ColoredPart>(part)), 0x010000U + static_cast<uint32_t>(part));
    }
    CHECK_EQUAL(lookOf(config.theme).message.text, 0xFFFFFFU); /* can be read on a dark message */
}

TEST(everyThemeHasItsPicture) {
    test::start();
    test::openMenu();
    const uint32_t first = currentHeader();
    CHECK(headerAt(headerUrl(first).text()).data != nullptr);
    config.theme.accent = 1;
    test::frame();
    CHECK(currentHeader() != first);
    CHECK(headerAt(headerUrl(currentHeader()).text()).data != nullptr);
    CHECK_EQUAL(fakeGfx.url, headerUrl(currentHeader()).text());
    config.theme.accent = 2; /* has that of the first one */
    test::frame();
    CHECK_EQUAL(currentHeader(), first);
}

TEST(showsAnOwnPictureOnceItIsThere) {
    const OwnTheme themes[] = {test::ownTheme("Beach"), test::ownTheme("Night")};
    test::start(nullptr, themes);
    test::openMenu();
    CHECK_EQUAL(box().wanted, 0U);
    const uint32_t builtIn = currentHeader();
    const int32_t loads = fakeGfx.loads;

    config.theme.accent = firstOwn;
    test::frames(3);
    const uint32_t wanted = box().wanted;
    CHECK_EQUAL(wanted & ThemeBox::placeMask, 1U);
    CHECK_EQUAL(currentHeader(), builtIn);
    CHECK_EQUAL(fakeGfx.loads, loads);
    answer(true);
    test::frame();
    const uint32_t beach = currentHeader();
    CHECK(beach != builtIn);
    CHECK_EQUAL(fakeGfx.loads, loads + 1);
    CHECK_EQUAL(fakeGfx.url, headerUrl(beach).text());
    CHECK(test::shows(">Main Page<")); /* the menu stays while the picture loads */
    test::frames(3);
    CHECK_EQUAL(box().wanted, wanted);

    /* The picture of before stays until the next answer, but nobody can ask for it any more. */
    CHECK_EQUAL(headerAt(headerUrl(beach).text()).height, int32_t{ThemeBox::mostHeaderLines});
    config.theme.accent = firstOwn + 1;
    test::frame();
    CHECK_EQUAL(box().wanted & ThemeBox::placeMask, 2U);
    CHECK_EQUAL(currentHeader(), beach);
    CHECK(!headerAt(headerUrl(beach).text()).data);
    answer(false); /* it has none */
    test::frame();
    CHECK_EQUAL(currentHeader(), builtIn);

    config.theme.accent = 1;
    test::frame();
    CHECK(currentHeader() != builtIn);
    CHECK(test::shows(">Main Page<"));
}
