#include "check.hpp"

#include "ol/ol.hpp"

#include <string>

using namespace ol;

namespace {

constexpr CatalogEntry cars[] = {
    {.name = "Fast car", .id = 0x11, .picture = {.name = 0xA1}},
    {.name = "Slow car", .id = 0x22, .picture = {}},
};
constexpr CatalogEntry boats[] = {
    {.name = "Boat", .id = 0x33, .picture = {.name = 0xB1, .square = true}},
};
constexpr CatalogGroup groups[] = {
    {.name = "Cars", .icon = icons::car, .entries = cars},
    {.name = "Boats", .icon = icons::boat, .entries = boats},
};

uint64_t chosen;

void choose(const CatalogEntry &entry) {
    chosen = entry.id;
}

constexpr Item lastOne = Action("Last one", [] {});

/* Those that a page shows, with their headings. */
std::string shownRows(const Page &page) {
    std::string text;
    for (const Item &item : page.items) {
        if (!item.isHidden()) {
            text += (text.empty() ? "" : ", ") + std::string(item.label());
        }
    }
    return text;
}

} // namespace

TEST(aCatalogListsItsGroups) {
    constexpr Catalog all = {.groups = groups, .choose = choose};
    Page page = {.title = "All"};
    all.open(page);
    CHECK_EQUAL(page.items.size(), 2);
    CHECK_EQUAL(page.items[0].label(), "Cars (2)");
    CHECK_EQUAL(page.items[1].label(), "Boats (1)");
    CHECK_EQUAL(page.items[1].currentIcon().texture, icons::boat);

    constexpr Catalog more = {.groups = groups, .choose = choose, .above = &lastOne};
    more.open(page);
    CHECK_EQUAL(page.items.size(), 3);
    CHECK_EQUAL(page.items[0].label(), "Last one");
    CHECK_EQUAL(page.items[1].label(), "Cars (2)");
}

TEST(aCatalogGroupListsItsEntries) {
    constexpr Catalog all = {.groups = groups, .choose = choose};
    Page page = {.title = "Boats"};
    all.openGroup(page, 1);
    CHECK_EQUAL(page.items.size(), 1);
    const Item &boat = page.items[0];
    CHECK_EQUAL(boat.label(), "Boat");
    CHECK_EQUAL(page.picture(boat).name, 0xB1);
    CHECK(page.picture(boat).square);
    boat.action()(boat);
    CHECK_EQUAL(chosen, 0x33);
}

TEST(aCatalogSaysMoreOnItsRows) {
    constexpr Catalog all = {
        .groups = groups,
        .choose = choose,
        .groupRow = [](const Item &row, const CatalogGroup &group) -> Item {
            return row.with(&group).shows(
                [](TextWriter &out, const Item &item) { out.append(item.context<CatalogGroup>().name); });
        },
        .entryRow = [](const Item &row, const CatalogEntry & /*entry*/) -> Item {
            return row.checkedWhile([](const Item &item) { return item.context<CatalogEntry>().id == chosen; });
        },
        .aboveEntries = [](const CatalogGroup &group) -> Item {
            return group.icon == icons::car ? lastOne : Catalog::noItem;
        },
    };
    Page page = {.title = "All"};
    all.open(page);
    char value[16];
    TextWriter out(value);
    page.items[1].shownText()(out, page.items[1]);
    CHECK_EQUAL(value, "Boats");

    chosen = 0;
    all.openGroup(page, 0);
    CHECK_EQUAL(shownRows(page), "Last one, Fast car, Slow car");
    CHECK_EQUAL(page.picture(page.items[0]).name, 0U);
    CHECK_EQUAL(page.picture(page.items[1]).name, 0xA1);
    CHECK_EQUAL(page.items[2].currentIcon().texture, 0U);
    CHECK(page.items[2].hasIcon()); /* so that the names stay where they are */
    page.items[2].action()(page.items[2]);
    CHECK_EQUAL(page.items[2].currentIcon().texture, icons::check);
    CHECK_EQUAL(page.items[1].currentIcon().texture, 0U);

    all.openGroup(page, 1);
    CHECK_EQUAL(shownRows(page), "Boat");
}

TEST(aCatalogPrefersTheGamesNames) {
    static constexpr CatalogEntry boats[] = {
        {.name = "Boat", .id = 1}, {.name = "Boat (old)", .id = 2}, {.name = "Raft"}};
    static constexpr CatalogGroup group = {.name = "Boats", .entries = boats};
    static char fromTheGame[] = "Bateau";
    constexpr Catalog all = {
        .groups = {&group, 1},
        .choose = choose,
        .gameNameOf = [](const CatalogEntry &entry) -> const char * { return entry.id != 0 ? fromTheGame : nullptr; },
    };
    Page page = {.title = "Boats"};
    all.openGroup(page, 0);
    fromTheGame[0] = 'X';
    CHECK_EQUAL(page.items[0].label(), "Bateau");
    CHECK_EQUAL(page.items[1].label(), "Bateau (old)");
    CHECK_EQUAL(page.items[2].label(), "Raft");
    CHECK_EQUAL(page.items[0].fixedId(), "Boat"); /* the same in every language */
}

TEST(aFullCatalogShowsTheGamesNameOnEveryRow) {
    static CatalogEntry shops[Catalog::mostEntries];
    for (CatalogEntry &shop : shops) {
        shop.name = "Shop";
    }
    static constexpr CatalogGroup group = {.name = "Shops", .entries = shops};
    constexpr Catalog all = {
        .groups = {&group, 1},
        .choose = choose,
        .gameNameOf = [](const CatalogEntry & /*entry*/) { return "Magasin de la vieille ville"; },
    };
    Page page = {.title = "Shops"};
    all.openGroup(page, 0);
    CHECK_EQUAL(page.items[0].label(), "Magasin de la vieille ville");
    CHECK_EQUAL(page.items[Catalog::mostEntries - 1].label(), "Magasin de la vieille ville");
}

TEST(whatWasUsedLastIsTheFirstOfAList) {
    LastUsed last;
    constexpr const char *names[] = {"A", "B", "C", "D", "E", "F"};
    CatalogEntry entries[count(names)];
    for (int32_t i = 0; i < count(entries); i++) {
        entries[i] = {.name = names[i], .id = (uint64_t{1} << 40U) + static_cast<uint64_t>(i)};
        last.add(entries[i]);
    }
    CHECK_EQUAL(last.at(0), entries[5].id);
    CHECK_EQUAL(last.at(4), entries[1].id); /* the oldest one made room */
    last.add(entries[3]);
    CHECK_EQUAL(last.at(0), entries[3].id);
    CHECK_EQUAL(last.at(1), entries[5].id);
    CHECK_EQUAL(last.at(2), entries[4].id);
    CHECK_EQUAL(last.at(3), entries[2].id);
    CHECK_EQUAL(last.at(4), entries[1].id);
}

TEST(whatWasUsedLastStandsOnTopOfACatalog) {
    LastUsed last;
    const Catalog all = {.groups = groups, .choose = choose, .above = &lastOne, .lastUsed = &last};
    Page page = {.title = "All"};
    all.open(page);
    CHECK_EQUAL(shownRows(page), "Last one, Cars (2), Boats (1)");
    const int32_t size = page.items.size();

    last.add(cars[0]);
    last.add({.name = "Of an older menu", .id = 0x99});
    last.add(boats[0]);
    all.open(page);
    CHECK_EQUAL(shownRows(page), "Last used, Boat, Fast car, All, Last one, Cars (2), Boats (1)");
    CHECK_EQUAL(page.items.size(), size); /* so that each row keeps its place */

    const Item &boat = page.items[1];
    CHECK_EQUAL(boat.currentIcon().texture, icons::boat);
    CHECK_EQUAL(page.picture(boat).name, 0xB1);
    CHECK_EQUAL(page.picture(page.items[0]).name, 0U);
    CHECK_EQUAL(page.picture(page.items[size - 1]).name, 0U);
    boat.action()(boat);
    CHECK_EQUAL(chosen, 0x33);
}

TEST(aCatalogSaysWhatStandsUnderItsPictures) {
    LastUsed last;
    last.add(boats[0]);
    const Catalog all = {
        .groups = groups,
        .choose = choose,
        .lastUsed = &last,
        .factsOf = [](PictureFacts &out, const CatalogEntry &entry) { out.addBar(entry.name, "", 1.0F); },
    };
    Page page = {.title = "All"};
    all.open(page);
    PictureFacts facts;
    page.facts(facts, page.items[1]);
    all.openGroup(page, 0);
    page.facts(facts, page.items[0]);
    CHECK_EQUAL(std::string(facts.bars[0].label), "Boat");
    CHECK_EQUAL(std::string(facts.bars[1].label), "Fast car");
}

TEST(whatWasUsedLastMayBeInOneOfSeveralCatalogs) {
    LastUsed last;
    const Page opened = {.title = "Boats"};
    const Item row = Submenu("My boats", opened);
    const CatalogBranch branches[] = {{.groups = {&groups[0], 1}}, {.row = &row, .groups = {&groups[1], 1}}};
    const Catalog both = {.choose = choose};
    Item items[LastUsed::rowCount];
    last.add(cars[1]);
    last.add(boats[0]);
    last.writeRows(items, both, branches);
    CHECK_EQUAL(items[1].label(), "Boat");
    CHECK_EQUAL(items[2].label(), "Slow car");
    char way[64];
    TextWriter toBoat(way);
    items[1].addedItem()(toBoat, items[1]);
    CHECK_EQUAL(way, "my_boats/boats/boat");
    TextWriter toCar(way);
    items[2].addedItem()(toCar, items[2]);
    CHECK_EQUAL(way, "cars/slow_car");
}
