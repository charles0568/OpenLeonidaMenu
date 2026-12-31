#include "check.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/nav.hpp"
#include "core/search.hpp"

#include <algorithm>
#include <utility>

using namespace ol;
using fake::Keyboard;

namespace {

void startWithKeyboard(const char *settings = nullptr) {
    test::start(settings);
    Keyboard::use();
    test::openMenu();
}

void searchFor(const char *text) {
    test::press(buttons::r3);
    Keyboard::confirm(text);
}

} // namespace

TEST(findsRowsOnThePageAndBelowIt) {
    startWithKeyboard();
    searchFor("car");
    CHECK(test::shows(">Search: car<"));
    CHECK(test::shows(">Cars<")); /* the page they are on */
    CHECK(test::shows(">Car A<"));
    CHECK(test::shows(">Car C<"));
    CHECK(!test::shows(">Scale<"));
    CHECK(test::shows(">1/4<"));

    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(aFoundRowWorks) {
    startWithKeyboard();
    searchFor("flag");
    const bool before = test::flag;
    test::press(buttons::cross);
    CHECK_EQUAL(test::flag, !before);
}

TEST(l3GoesToTheOwnPlaceOfAFoundRow) {
    startWithKeyboard();
    searchFor("comet");
    CHECK(test::shows(">Go to<"));
    test::press(buttons::l3);
    CHECK(!test::shows(">Search: comet<"));
    CHECK_EQUAL(selectedItem()->label(), "Comet");
    CHECK(!test::shows(">Go to<"));
    test::press(buttons::circle);
    CHECK(test::shows("Garage"));
    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(l3GoesToARowThatOpensAPageAndNotIntoIt) {
    startWithKeyboard();
    searchFor("fast");
    test::press(buttons::l3);
    CHECK_EQUAL(selectedItem()->label(), "Fast (2)");
    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(l3DoesNothingWithoutAFoundRow) {
    startWithKeyboard();
    searchFor("xyz");
    CHECK(!test::shows(">Go to<"));
    test::press(buttons::l3);
    CHECK(test::shows(">Nothing found<"));
}

TEST(aFoundRowKeepsItsPicture) {
    startWithKeyboard();
    searchFor("car b");
    CHECK_EQUAL(selectedItem()->context<Texture>().name, 0xB1U);
    CHECK(test::shows(">Car B<"));
}

TEST(searchingAgainStartsAtTheSamePage) {
    startWithKeyboard();
    searchFor("car");
    test::press(buttons::padDown);
    searchFor("speed");
    CHECK(Keyboard::start == u"car");
    CHECK(test::shows(">Speed<"));
    CHECK(!test::shows(">Car A<"));
    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(tellsWhenNothingIsFound) {
    startWithKeyboard();
    searchFor("xyz");
    CHECK(test::shows(">Nothing found<"));
    test::press(buttons::cross);
    test::press(buttons::circle);
    CHECK(test::shows("Main Page"));
}

TEST(theMenuWaitsForTheKeyboard) {
    startWithKeyboard();
    test::press(buttons::r3);
    CHECK_EQUAL(Keyboard::opened, 1);
    test::press(buttons::circle); /* on the keyboard */
    CHECK(isMenuOpen());

    /* The HUD may be gone behind the keyboard. */
    test::game.isHudVisible = false;
    test::frames(100);
    CHECK(isMenuOpen());
    Keyboard::cancel();
    test::frame(buttons::circle);
    CHECK(isMenuOpen());
    test::game.isHudVisible = true;
    test::frames(3);
    CHECK(test::shows("Main Page"));
    test::press(buttons::circle);
    CHECK(!isMenuOpen());
}

TEST(theOpenComboEndsALostKeyboard) {
    startWithKeyboard();
    test::press(buttons::r3);
    test::frames(3);
    CHECK(isTyping());
    test::press(test::openCombo);
    CHECK(!isTyping());
    CHECK(!isMenuOpen());
}

TEST(onlyATapSearches) {
    startWithKeyboard();
    CHECK_EQUAL(test::frame(buttons::r3) & buttons::r3, buttons::r3);
    for (int32_t i = 0; i < 40; i++) {
        test::frame(buttons::r3);
    }
    test::frame();
    CHECK_EQUAL(Keyboard::opened, 0);

    test::frame(buttons::r3);
    test::frame(buttons::r3 | buttons::padRight); /* closes the menu */
    test::frame();
    CHECK(!isMenuOpen());
    CHECK_EQUAL(Keyboard::opened, 0);
}

TEST(searchingCanBeSwitchedOff) {
    startWithKeyboard("search_r3=0\n");
    CHECK_EQUAL(test::frame(buttons::r3) & buttons::r3, 0U);
    test::frame();
    CHECK_EQUAL(Keyboard::opened, 0);
}

/* --- What is found --------------------------------------------------------------------------- */

namespace {

constexpr CatalogEntry boats[] = {{.name = "Caf\u00c9 Racer"}, {.name = "Barge"}};
constexpr CatalogEntry bikes[] = {{.name = "Racer 500"}, {.name = "Old bike"}};
constexpr CatalogGroup groups[] = {{.name = "Boats", .entries = boats}, {.name = "Bikes", .entries = bikes}};
const char *chosen;
constexpr Catalog catalog = {
    .groups = groups,
    .choose = [](const CatalogEntry &entry) { chosen = entry.name; },
};
Page catalogPage = {.title = "Spawn"};

int32_t openings;
constexpr Item hiddenItems[] = {Info("Racer details", nullptr)};
constexpr Page hiddenPage = {
    .title = "Hidden",
    .items = hiddenItems,
    .opened = [](const Page & /*page*/) { openings++; },
};
extern const Page loopPage;
constexpr Item loopItems[] = {
    Section("Racer"),
    Submenu("Loop", loopPage),
    Submenu("Racers", hiddenPage),
};
constexpr Page loopPage = {.title = "Loop", .items = loopItems};

} // namespace

TEST(findsTheEntriesOfACatalog) {
    catalog.open(catalogPage);
    const Page &found = search(catalogPage, "RACER");
    CHECK_EQUAL(found.items.size(), 4); /* with the names of both groups */
    CHECK_EQUAL(std::string(found.items[0].label()), "Boats");
    CHECK_EQUAL(std::string(found.items[3].label()), "Racer 500");
    found.items[3].action()(found.items[3]);
    CHECK_EQUAL(std::string(chosen), "Racer 500");
    CHECK_EQUAL(found.picture(found.items[3]).name, 0U);

    CHECK_EQUAL(search(catalogPage, " cafe  ra ").items.size(), 2);
    CHECK_EQUAL(std::string(search(catalogPage, "racer x").items[0].label()), "Nothing found");
}

TEST(findsRowsByWordsThatTheirLabelDoesNotShow) {
    static constexpr CatalogEntry cars[] = {
        {.name = "Sultan", .foundBy = "Karin"},
        {.name = "Futo GT", .foundBy = "Karin"},
        {.name = "Karina", .foundBy = "Vapid"},
        {.name = "Bus"},
    };
    static constexpr CatalogGroup made[] = {{.name = "Cars", .entries = cars}};
    static constexpr Catalog makes = {
        .groups = made,
        .choose = [](const CatalogEntry &entry) { chosen = entry.name; },
        .usesFoundBy = true,
    };
    static Page page = {.title = "Spawn"};
    makes.open(page);
    const Page &found = search(page, "karin");
    CHECK_EQUAL(found.items.size(), 4); /* with the name of the group */
    CHECK_EQUAL(std::string(found.items[1].label()), "Sultan");
    CHECK_EQUAL(std::string(found.items[2].label()), "Futo GT");
    CHECK_EQUAL(std::string(found.items[3].label()), "Karina");
    found.items[2].action()(found.items[2]);
    CHECK_EQUAL(std::string(chosen), "Futo GT");

    /* Each word may be in either of them. */
    CHECK_EQUAL(search(page, "KARIN fu").items.size(), 2);
    CHECK_EQUAL(std::string(search(page, "gt kar").items[1].label()), "Futo GT");
    CHECK_EQUAL(std::string(search(page, "vapid karin").items[1].label()), "Karina");
    CHECK_EQUAL(std::string(search(page, "karin bus").items[0].label()), "Nothing found");

    /* Another catalog with the same entries leaves them to that one. */
    static constexpr Catalog sounds = {.groups = made, .choose = [](const CatalogEntry & /*entry*/) {}};
    static Page soundPage = {.title = "Sound"};
    sounds.open(soundPage);
    CHECK_EQUAL(search(soundPage, "karin").items.size(), 2);
    CHECK_EQUAL(std::string(search(soundPage, "karin").items[1].label()), "Karina");

    /* With a whole word of them, the rows that only have it in their label come last. */
    static Page spawnPage;
    spawnPage = {
        .title = "Spawn",
        .opened = [](const Page & /*page*/) { makes.open(spawnPage); },
        .keepsRows = true,
    };
    static constexpr Item above[] = {Info("Karin poster", nullptr), Submenu("Spawn", spawnPage)};
    static constexpr Page first = {.title = "First", .items = above};
    const Page &named = search(first, "karin");
    CHECK_EQUAL(named.items.size(), 6);
    CHECK_EQUAL(std::string(named.items[0].label()), "Spawn: Cars");
    CHECK_EQUAL(std::string(named.items[3].label()), "Karina"); /* an entry with its own make */
    CHECK_EQUAL(std::string(named.items[4].label()), "First");
    CHECK_EQUAL(std::string(named.items[5].label()), "Karin poster");
    CHECK_EQUAL(search(first, "futo karin").items.size(), 2);
    const Page &part = search(first, "kari");
    CHECK_EQUAL(part.items.size(), 5);
    CHECK_EQUAL(std::string(part.items[0].label()), "Karin poster");

    static constexpr Item items[] = {Toggle("Flag", test::flag).foundBy("banner ensign"), Info("Other", nullptr)};
    static constexpr Page plain = {.title = "Plain", .items = items};
    CHECK_EQUAL(std::string(search(plain, "ensign").items[0].label()), "Flag");
    CHECK_EQUAL(search(plain, "ensign fl").items.size(), 1);
    CHECK_EQUAL(std::string(search(plain, "ensign other").items[0].label()), "Nothing found");
}

/* The groups of a catalog share their rows, so the last one that was searched is not the one of the row. */
TEST(aFoundEntryOfACatalogIsTheOneThatIsUsed) {
    static Page page = {.title = "Spawn"};
    catalog.open(page);
    Navigation navigation(page, 10, test::openCombo);
    Input input;
    const auto tap = [&](uint32_t button) {
        input = nextInput(input, button, button, {}, {});
        navigation.update(input);
        input = nextInput(input, 0, 0, {}, {});
        navigation.update(input);
    };
    tap(test::openCombo);
    navigation.show(search(page, "racer"));
    chosen = "";
    tap(buttons::cross);
    CHECK_EQUAL(std::string(chosen), "Caf\u00c9 Racer");
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(chosen), "Racer 500");
}

TEST(aFoundEntryKeepsTheNameOfTheGame) {
    static constexpr Catalog translated = {
        .groups = groups,
        .choose = [](const CatalogEntry &entry) { chosen = entry.name; },
        .gameNameOf = [](const CatalogEntry &entry) { return &entry == &boats[0] ? "Bateau" : "Velo"; },
    };
    static Page page = {.title = "Spawn"};
    translated.open(page);
    const Page &found = search(page, "bateau");
    CHECK_EQUAL(found.items.size(), 2);
    CHECK_EQUAL(std::string(found.items[1].label()), "Bateau");
}

/* Two catalogs in one menu use the same pages for their groups. */
TEST(findsTheEntriesOfAllLists) {
    static Page spawnPage;
    static Page soundPage;
    static const char *sound;
    static constexpr Catalog sounds = {
        .groups = groups,
        .choose = [](const CatalogEntry &entry) { sound = entry.name; },
        .gameNameOf = [](const CatalogEntry &entry) { return &entry == &bikes[1] ? "Vieux velo" : nullptr; },
    };
    spawnPage = {
        .title = "Spawn",
        .opened = [](const Page & /*page*/) { catalog.open(spawnPage); },
        .keepsRows = true,
    };
    soundPage = {
        .title = "Sound",
        .opened = [](const Page & /*page*/) { sounds.open(soundPage); },
        .keepsRows = true,
    };
    static constexpr Item items[] = {
        Submenu("Spawn", spawnPage),
        Submenu("Sound", soundPage),
        Info("Old bikes", nullptr),
    };
    static constexpr Page first = {.title = "First", .items = items};
    Navigation navigation(first, 10, test::openCombo);
    Input input;
    const auto tap = [&](uint32_t button) {
        input = nextInput(input, button, button, {}, {});
        navigation.update(input);
        input = nextInput(input, 0, 0, {}, {});
        navigation.update(input);
    };
    tap(test::openCombo);
    const Page &found = search(first, "bike");
    navigation.show(found);
    const char *const expected[] = {"Old bikes", "Spawn", "Bikes (2)", "Spawn: Bikes",
                                    "Old bike",  "Sound", "Bikes (2)"};
    CHECK_EQUAL(found.items.size(), count(expected));
    for (int32_t i = 0; i < std::min(found.items.size(), count(expected)); i++) {
        CHECK_EQUAL(std::string(found.items[i].label()), expected[i]);
    }
    chosen = sound = "";
    tap(buttons::padDown);
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(chosen), "Old bike");
    CHECK_EQUAL(std::string(sound), "");

    /* A group opens with its own entries. */
    tap(buttons::padUp);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(navigation.top().page->items[1].label()), "Old bike");
    tap(buttons::circle);
    tap(buttons::padDown);
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(navigation.top().page->items[1].label()), "Vieux velo");
    tap(buttons::padDown);
    tap(buttons::cross);
    CHECK_EQUAL(std::string(sound), "Old bike");
}

/* The parts are a list in the list of the harbor, before its boats. */
TEST(findsTheEntriesOfAListInAList) {
    startWithKeyboard();
    for (const auto &[name, id] : {std::pair{"anchor", 41U}, std::pair{"canoe", 1031U}}) {
        test::car = 0;
        searchFor(name);
        test::press(buttons::cross);
        CHECK_EQUAL(test::car, id);
        test::press(buttons::circle);
    }
}

TEST(findsRowsThatAreAlwaysThere) {
    static int32_t value;
    static constexpr IntRange values = {.min = 0, .max = 100, .step = 1, .initial = 0};
    static constexpr Item timeItems[] = {Number("Hour", value, values)};
    static constexpr Page timePage = {
        .title = "Time",
        .items = timeItems,
        .opened = [](const Page & /*page*/) { value = 12; },
        .hasFixedRows = true,
    };
    static constexpr Item items[] = {Submenu("Clock", timePage)};
    static constexpr Page first = {.title = "First", .items = items};
    const Page &found = search(first, "hour");
    CHECK_EQUAL(found.items.size(), 2);
    value = 3;
    const PageRow row = openOriginOf(found, found.items[1]);
    CHECK_EQUAL(value, 12);
    CHECK(row.page == &timePage && row.item == &timeItems[0]);
}

TEST(tellsWhenThereAreMoreRowsThanFit) {
    static CatalogEntry entries[Catalog::mostEntries];
    for (CatalogEntry &entry : entries) {
        entry.name = "Entry";
    }
    static constexpr CatalogGroup many[] = {{.name = "Many", .entries = entries}};
    static constexpr Catalog full = {.groups = many, .choose = [](const CatalogEntry & /*entry*/) {}};
    static Page page = {.title = "Full"};
    full.open(page);
    const Page &found = search(page, "entry");
    CHECK_EQUAL(std::string(found.items[found.items.size() - 1].label()), "There is more: add a word");
    CHECK_EQUAL(std::string(found.items[found.items.size() - 2].label()), "Entry");
    CHECK_EQUAL(search(page, "nothing like it").items.size(), 1);
}

TEST(aSearchLeavesPagesAloneThatHaveToBeOpened) {
    openings = 0;
    const Page &found = search(loopPage, "racer");
    CHECK_EQUAL(found.items.size(), 1);
    CHECK_EQUAL(std::string(found.items[0].label()), "Racers");
    CHECK_EQUAL(openings, 0);
}

TEST(findsWhatWasUsedLastOnlyOnce) {
    static LastUsed last;
    last = {};
    last.add(bikes[1]);
    static constexpr CatalogBranch branch = {.groups = groups};
    Item items[LastUsed::rowCount + 1];
    last.writeRows(items, catalog, {&branch, 1});
    items[LastUsed::rowCount] = Info("Old boat", nullptr);
    const Page page = {.title = "Spawn", .items = items};
    const Page &found = search(page, "old");
    CHECK_EQUAL(found.items.size(), 1);
    CHECK_EQUAL(std::string(found.items[0].label()), "Old boat");
}

/* So that a list leaves room for the other rows, also when a page before it looks up its values. */
TEST(aListBelowAPageWithFixedRowsComesLast) {
    static Page listPage;
    listPage = {
        .title = "List",
        .opened = [](const Page & /*page*/) { catalog.open(listPage); },
        .keepsRows = true,
    };
    static constexpr Item listItems[] = {Submenu("List", listPage)};
    static constexpr Page fixedPage = {
        .title = "Fixed", .items = listItems, .opened = [](const Page & /*page*/) {}, .hasFixedRows = true};
    static constexpr Item items[] = {Submenu("Fixed", fixedPage), Submenu("Racers", loopPage), Section("Racer")};
    static constexpr Page first = {.title = "First", .items = items};
    const Page &found = search(first, "racer");
    CHECK_EQUAL(std::string(found.items[0].label()), "Racers");
    CHECK_EQUAL(std::string(found.items[found.items.size() - 1].label()), "Racer 500");
    found.items[found.items.size() - 1].action()(found.items[found.items.size() - 1]);
    CHECK_EQUAL(std::string(chosen), "Racer 500");
}
