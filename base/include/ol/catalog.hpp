#pragma once

#include "ol/menu.hpp"

/* Pages for a long list in groups, such as the vehicles: one page with the groups, and one for each
 * group with its entries and their pictures. */

namespace ol {

struct CatalogEntry {
    const char *name = "";
    uint64_t id = 0;
    Texture picture;
    const char *rowId = nullptr; /* for a name that is in the player's language: see Item::id */

    /* More words that a search finds it by, such as who makes a car: see Item::foundBy and Catalog::usesFoundBy. */
    const char *foundBy = nullptr;
};

struct CatalogGroup {
    const char *name = "";
    uint32_t icon = 0;
    List<const CatalogEntry> entries;
};

class LastUsed;

struct Catalog {
    static constexpr int32_t mostGroups = 51;
    static constexpr int32_t mostEntries = 400; /* in one group */
    static constexpr int32_t mostExtra = 4;     /* more items above the groups */

    List<const CatalogGroup> groups;
    void (*choose)(const CatalogEntry &entry) = nullptr;
    const OffsetId *needs = nullptr;
    const Item *above = nullptr; /* one more item, above the groups */
    List<const Item> extra;      /* more items above the groups, after `above` */

    /* Whether a search finds the entries by their `foundBy` too. For one of several catalogs with the same entries, so
     * that such a search lists each of them once. */
    bool usesFoundBy = false;

    /* The names of the entries are the same in every language, such as those of vehicles. What gameNameOf says always
     * is. */
    bool areNames = false;

    /* What stands on top of the page with the groups. */
    LastUsed *lastUsed = nullptr;

    /* The game's own name for an entry in the player's language, or nullptr to show the name in the list. A note at
     * the end of that name, such as "(old)", stays behind the game's name. */
    const char *(*gameNameOf)(const CatalogEntry &entry) = nullptr;

    /* What stands under the picture of an entry: see Page::facts. */
    void (*factsOf)(PictureFacts &out, const CatalogEntry &entry) = nullptr;

    /* For more on a row than its name, such as a check mark on what the player already has. They get the row, and
     * return the one to show. An entry's row has the entry with it: see Item::with. */
    Item (*groupRow)(const Item &row, const CatalogGroup &group) = nullptr;
    Item (*entryRow)(const Item &row, const CatalogEntry &entry) = nullptr;

    /* One more item above the entries of each group. For a group without one, return Catalog::noItem. */
    Item (*aboveEntries)(const CatalogGroup &group) = nullptr;

    static constexpr Item noItem = Info("", nullptr).thereWhile([](const Item & /*item*/) { return false; });

    /* Fills the page with the groups. Call it from the page's `opened`. */
    void open(Page &page) const;

    /* Fills the page with the entries of one group. */
    void openGroup(Page &page, int32_t group) const;
};

/* One of several catalogs that a page leads to. */
struct CatalogBranch {
    const Item *row = nullptr; /* that opens it, or nullptr when the groups are on the page itself */
    List<const CatalogGroup> groups;
};

/*
 * The entries that the player chose last, the newest first. They stand on top of a catalog that has them, and stay
 * after a restart with their setting:
 *
 *     LastUsed lastVehicles;
 *
 *     const Setting settings[] = {{"last_vehicles", lastVehicles.numbers()}};
 *
 *     void choose(const CatalogEntry &entry) {
 *         lastVehicles.add(entry);
 *         ...
 *     }
 */
class LastUsed {
  public:
    static constexpr int32_t most = 5;
    static constexpr int32_t rowCount = most + 2; /* with a heading above them, and one above the other rows */

    /* For a page whose rows have to be there before it is opened. */
    static constexpr Item emptyRow = Catalog::noItem;

    /* One that is there already becomes the newest. */
    void add(const CatalogEntry &entry);

    /* The id, or 0. */
    [[nodiscard]] uint64_t at(int32_t place) const;

    /* For the settings. */
    [[nodiscard]] constexpr List<uint32_t> numbers() { return numbers_; }

    /* For a page that leads to several catalogs: fills the first `rowCount` rows on it, from its `opened`. The catalog
     * says what they do. What is not in any of the branches is left out. */
    void writeRows(List<Item> rows, const Catalog &catalog, List<const CatalogBranch> branches);

  private:
    struct Row {
        const Catalog *catalog = nullptr;
        CatalogBranch branch;
        int32_t group = 0;
        int32_t entry = 0;
        char label[64] = {};

        [[nodiscard]] const CatalogEntry &chosen() const { return branch.groups[group].entries[entry]; }
        bool find(uint64_t id, List<const CatalogBranch> branches);
    };

    friend struct Catalog;
    static const CatalogEntry &entryOf(const Item &item) { return item.context<Row>().chosen(); }
    static void writeWay(TextWriter &out, const Item &item);

    uint32_t numbers_[most * 2] = {};
    Row rows_[most];
};

} // namespace ol
