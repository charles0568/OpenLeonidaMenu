#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/picture.hpp"
#include "ol_loader/theme_text.hpp"
#include "ol_loader/themes.hpp"

#include "default_theme.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>

using namespace ol;
using namespace ol::loader;

namespace {

/* As on the console, with the default theme of this menu. */
ThemeText read(std::string_view text) {
    return readThemeText(text, defaultThemeText);
}

bool areSame(const Look &a, const Look &b) {
    return __builtin_memcmp(&a, &b, sizeof(Look)) == 0;
}

std::string pictureOf(uint32_t width, uint32_t height, const Color &color) {
    return writePng({.width = width, .height = height, .pixels = std::vector<Color>(size_t{width} * height, color)});
}

/* A folder with themes, and what the core does with them. */
struct Player {
    SongFolder folder;
    std::unique_ptr<ThemeBox> box = std::make_unique<ThemeBox>();
    ThemePictures pictures{Process(1), reinterpret_cast<uint64_t>(box.get()), folder.path()};

    void add(const std::string &theme) const { std::filesystem::create_directory(folder.path(theme)); }
    void add(const std::string &theme, const std::string &file, const std::string &bytes) const {
        add(theme);
        folder.write(theme + "/" + file, bytes);
    }

    void readAll() const { readThemes(folder.path(), defaultThemeText, *box); }

    const ThemeBox::Answer &ask(uint32_t place) {
        const uint32_t number = (box->wanted >> ThemeBox::placeBits) + 1;
        box->wanted = (number << ThemeBox::placeBits) | (place + 1);
        pictures.poll();
        return box->answer;
    }
};

} // namespace

TEST(theDefaultThemeSaysEverything) {
    const auto [look, problems, missing] = readThemeText(defaultThemeText, "");
    CHECK(problems.empty());
    CHECK(missing.empty());
    CHECK(areSame(look, read("").look));
    CHECK(!readThemeText("", "").missing.empty());
}

TEST(aNameTakesItsColorAlongFromTheTheme) {
    constexpr const char *usual = R"([colors]
main = "#000001"
other = "#000002"
[fonts]
texts = "book"
[row]
text = "main"
value = "other"
font = "texts"
[title]
background = ["main", "#000003"])";
    const Look look = readThemeText("[colors]\nmain = \"#00000A\"\n[fonts]\ntexts = \"machine\"", usual).look;
    CHECK_EQUAL(look.row.text, 10U);
    CHECK_EQUAL(look.row.value, 2U);
    CHECK_EQUAL(look.title.bar.background.from, 10U);
    CHECK_EQUAL(look.title.bar.background.to, 3U);
    CHECK(look.rows.style.font == TextFont::Machine);
}

TEST(readsWhatAThemeSays) {
    const auto [look, problems, missing] = read(R"(# My theme
[colors]
mine = "#000001"
[ fonts ]
special = "machine"  # for the title

[menu]
background = ["mine", '#3a1a3c' , ]
gradient = "down"# no space
opacity=0
  corner_radius = 0
[header]
align = "right"
[menu.border]
show = true
color = "mine"
width = 3
[menu.lines]
show = false
width = 5
[title]
font = "special"
[row]
font = "sans"
bold = true
[explanation]
font = "book"
bold = true
[message]
text_size = 20
[message.problem]
background = "mine"
[card.bars]
filled = "mine"
font = "special"
corner_radius = 0)");
    CHECK(problems.empty());
    CHECK(missing.empty());
    CHECK_EQUAL(look.menu.background.from, 1U);
    CHECK_EQUAL(look.menu.background.to, 0x3A1A3CU);
    CHECK(look.menu.background.direction == Direction::Down);
    CHECK_EQUAL(look.menu.background.opacity, 0);
    CHECK(look.header.align == Align::Right);
    CHECK_EQUAL(look.menu.radius, 0);
    CHECK_EQUAL(look.menu.border.color, 1U);
    CHECK_EQUAL(look.menu.border.width, 3);
    CHECK_EQUAL(look.menu.lines.width, 0);
    CHECK(look.title.bar.style.font == TextFont::Machine);
    CHECK(look.rows.style.font == TextFont::SansBold);
    CHECK(look.explanation.style.font == TextFont::Book); /* which is never bold */
    CHECK_EQUAL(look.message.style.size, 20);
    CHECK_EQUAL(look.problem.style.size, 20);
    CHECK(look.problem.background.isPlain());
    CHECK_EQUAL(look.card.bars.filled, 1U);
    CHECK(look.card.bars.style.font == TextFont::Machine);
    CHECK_EQUAL(look.card.bars.radius, 0);
}

TEST(readsTheExamplesOfTheDocs) {
    constexpr std::string_view start = "```toml\n";
    std::ifstream file("base/docs/THEMES.md");
    const std::string page{std::istreambuf_iterator<char>(file), {}};
    int32_t examples = 0;
    for (size_t from = page.find(start); from != std::string::npos; from = page.find(start, from)) {
        from += start.size();
        CHECK(read(page.substr(from, page.find("```", from) - from)).problems.empty());
        examples++;
    }
    CHECK(examples > 0);
}

TEST(everythingInAThemeIsOptional) {
    for (const char *text : {"", "\n\n", "# only a note", "\xef\xbb\xbf", "[menu]", "[menu] # nothing"}) {
        const auto [look, problems, missing] = read(text);
        CHECK(problems.empty());
        CHECK(areSame(look, read("").look));
    }
}

TEST(saysWhatIsWrongInATheme) {
    /* As an editor on Windows writes it. */
    const auto [look, problems, missing] = read("\xef\xbb\xbfopacity = 5\r\n"
                                                "[colors]\r\n"
                                                "wrong = \"black\"\r\n"
                                                "worse = 5\r\n"
                                                "[fonts]\r\n"
                                                "special = \"Comic\"\r\n"
                                                "[title]\r\n"
                                                "blink = true\r\n"
                                                "text = \"red\"\r\n"
                                                "text_size = \"30\"\r\n"
                                                "font = \"Comic\"\r\n"
                                                "bold = \"yes\"\r\n"
                                                "counter = #333333\r\n"
                                                "previous_page = \"#444444\r\n"
                                                "background = [\"#444444\"]\r\n"
                                                "gradient = \"up\"\r\n"
                                                "opacity = 250\r\n"
                                                "opacity = 20\r\n"
                                                "[titel]\r\n"
                                                "text = \"#444444\"\r\n"
                                                "[menu\r\n"
                                                "corner radius = 5\r\n"
                                                "[title]\r\n"
                                                "just words\r\n");
    const std::vector<std::string> expected = {
        "line 1: \"opacity\" is in no section",
        "line 3: \"black\" is not a colour like \"#E8705A\"",
        "line 4: 5 is not a colour like \"#E8705A\"",
        "line 6: \"Comic\" is not a font of the game",
        "line 8: \"blink\" is not known in [title]",
        "line 9: \"red\" is not a colour like \"#E8705A\" or a name from [colors]",
        "line 10: \"30\" is not a whole number without quotes",
        "line 11: \"Comic\" is not a font of the game or a name from [fonts]",
        "line 12: \"yes\" is not true or false, without quotes",
        "line 13: \"#333333\" cannot be read; colours and words need quotes, such as \"#E8705A\"",
        "line 14: \"\"#444444\" cannot be read; colours and words need quotes, such as \"#E8705A\"",
        "line 15: [\"#444444\"] is not a colour, or two of them such as [\"#E8705A\", \"#5A0C14\"]",
        "line 16: \"up\" is not one of these: \"right\" \"down\"",
        "line 17: 250 has to be from 0 to 100",
        "line 18: \"opacity\" is there already",
        "line 20: \"text\" is not known in [titel]",
        "line 21: \"[menu\" is not like [section]",
        "line 22: \"corner radius = 5\" is not like name = value",
        "line 23: [title] is there already",
        "line 24: \"just words\" is not like name = value",
    };
    CHECK_EQUAL(problems.size(), expected.size());
    for (size_t i = 0; i < std::min(problems.size(), expected.size()); i++) {
        CHECK_EQUAL(problems[i], expected[i]);
    }
    CHECK(areSame(look, read("").look)); /* nothing of it can be used */
}

TEST(survivesAThemeOfNoise) {
    std::string noise;
    uint32_t number = 1;
    for (int32_t i = 0; i < 20000; i++) {
        number = (number * 1103515245U) + 12345U;
        noise += static_cast<char>(number >> 16U);
    }
    CHECK(!read(noise).problems.empty());
    CHECK_EQUAL(read(noise + "\n[header]\nheight = 123").look.header.height, 123);
}

TEST(listsTheThemesInTheirFolders) {
    const Player player;
    player.add("beach", "theme.toml", "[menu]\ncorner_radius = 1");
    player.add("Anna", "Theme.TOML", "[menu]\ncorner_radius = 2");
    player.add("Pictures only", "header.png", "");
    player.add("empty");
    player.add(".hidden", "theme.toml", "");
    player.add(" space", "theme.toml", "");
    player.add(std::string(OwnTheme::nameSize, 'x'), "theme.toml", "");
    player.add("huge", "theme.toml", "[menu]\ncorner_radius = 3\n" + std::string(100000, '#'));
    std::filesystem::create_directories(player.folder.path("odd/theme.toml"));
    player.folder.write("readme.txt", "");
    player.readAll();
    CHECK_EQUAL(player.box->count, 5);
    CHECK_EQUAL(player.box->themes[0].name, "Anna");
    CHECK_EQUAL(player.box->themes[0].look.menu.radius, 2);
    CHECK_EQUAL(player.box->themes[1].name, "beach");
    CHECK_EQUAL(player.box->themes[1].look.menu.radius, 1);
    CHECK_EQUAL(player.box->themes[2].name, "huge");
    CHECK(areSame(player.box->themes[2].look, read("").look)); /* its text is too large */
    CHECK_EQUAL(player.box->themes[3].name, "odd");
    CHECK_EQUAL(player.box->themes[4].name, "Pictures only");
}

TEST(makesTheFolderAndTakesOnlySoMany) {
    const Player player;
    const std::string folder = player.folder.path("themes");
    readThemes(folder, defaultThemeText, *player.box);
    CHECK_EQUAL(player.box->count, 0);
    CHECK(std::filesystem::is_directory(folder));
    for (int32_t i = 10; i < 30; i++) {
        player.add("themes/" + std::to_string(i), "theme.toml", "");
    }
    readThemes(folder, defaultThemeText, *player.box);
    CHECK_EQUAL(player.box->count, int32_t{ThemeBox::most});
    CHECK_EQUAL(player.box->themes[ThemeBox::most - 1].name, "25");
}

TEST(givesTheHeaderOfTheChosenTheme) {
    Player player;
    player.add("a", "HEADER.png", pictureOf(1000, 10, {40, 50, 60, 0}));
    player.add("a", "theme.toml", "[menu]\nbackground = \"#070809\"\n[header]\nheight = 95");
    player.add("b", "header.png", pictureOf(403, 109, {10, 20, 30, 255}));
    player.add("b", "theme.toml", "[header]\nheight = 190");
    player.readAll();
    player.pictures.poll();
    CHECK_EQUAL(player.box->answer.wanted, 0U);

    const ThemeBox::Answer &answer = player.ask(0);
    CHECK_EQUAL(answer.wanted, player.box->wanted);
    CHECK(answer.hasHeader != 0);
    CHECK_EQUAL(answer.headerLines, 109);
    CHECK_EQUAL(player.box->header[0], 7); /* nothing but the background */
    CHECK_EQUAL(player.box->header[(806 * 109 * 3) - 1], 9);
    CHECK_EQUAL(player.box->header[806 * 109 * 3], 0);

    player.ask(1);
    CHECK(answer.hasHeader != 0);
    CHECK_EQUAL(answer.headerLines, 218);
    CHECK_EQUAL(player.box->header[0], 10);
    CHECK_EQUAL(std::end(player.box->header)[-1], 30);

    /* Its files went in the meantime. */
    std::filesystem::remove_all(player.folder.path("b"));
    player.ask(1);
    CHECK_EQUAL(answer.wanted, player.box->wanted);
    CHECK_EQUAL(answer.hasHeader, 0U);
}

TEST(refusesAFileThatIsTooLarge) {
    Player player;
    player.add("a", "header.png", pictureOf(806, 218, {1, 2, 3, 255}) + std::string(0x800000, '\0'));
    player.readAll();
    const ThemeBox::Answer &answer = player.ask(0);
    CHECK_EQUAL(answer.wanted, player.box->wanted);
    CHECK_EQUAL(answer.hasHeader, 0U);

    /* A place that is no theme. */
    player.ask(ThemeBox::most);
    CHECK(answer.wanted != player.box->wanted);
}
