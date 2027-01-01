#include "ol/catalog.hpp"

#include "core/row_id.hpp"
#include "core/row_path.hpp"

namespace ol {

namespace {

/* One catalog is open at a time, so all of them share these. */
const Catalog *current;
Item groupItems[LastUsed::rowCount + 1 + Catalog::mostExtra + Catalog::mostGroups]; /* with the items above them */
char groupLabels[Catalog::mostGroups][64];
Page groupPages[Catalog::mostGroups];
Item entryItems[1 + Catalog::mostEntries]; /* with the one above them */
char gameNames[Catalog::mostEntries * 32]; /* one after the other, with room for a full list */
size_t gameNamesLength;

Texture pictureOf(const Item &item) {
    const bool isEntry = !current->aboveEntries || &item != entryItems;
    return isEntry ? item.context<CatalogEntry>().picture : Texture{};
}

void writeFacts(PictureFacts &out, const Item &item) {
    if (current->factsOf) {
        current->factsOf(out, item.context<CatalogEntry>());
    }
}

void choose(const Item &item) {
    current->choose(item.context<CatalogEntry>());
}

/* Without those there is no room for. */
int32_t entryCountOf(const CatalogGroup &group) {
    return clamp(group.entries.size(), 0, Catalog::mostEntries);
}

/* The items of a group in the current catalog. */
List<const Item> itemsOf(const CatalogGroup &group) {
    return {entryItems, entryCountOf(group) + (current->aboveEntries ? 1 : 0)};
}

/* What stands in brackets at the end of a name, with the space before it. */
const char *noteOf(const char *name) {
    while (*name != '\0' && (name[0] != ' ' || name[1] != '(')) {
        name++;
    }
    return name;
}

/* The name in the list is the same in every language. */
const char *rowIdOf(const Catalog &catalog, const CatalogEntry &entry) {
    return entry.rowId || !catalog.gameNameOf ? entry.rowId : entry.name;
}

const char *gameNameOf(const Catalog &catalog, const CatalogEntry &entry) {
    return catalog.gameNameOf ? catalog.gameNameOf(entry) : nullptr;
}

/* Copied when it comes from the game, which may move its texts. */
const char *nameOf(const CatalogEntry &entry) {
    const char *const name = gameNameOf(*current, entry);
    constexpr size_t longest = 64;
    if (!name || gameNamesLength + longest > sizeof gameNames) {
        return entry.name;
    }
    TextWriter copy(&gameNames[gameNamesLength], longest);
    copy.append(name, noteOf(entry.name));
    gameNamesLength += copy.length() + 1;
    return copy.text();
}

/* `shown` is the name of the entry, or the game's name for it. */
RowText textOf(const Catalog &catalog, const CatalogEntry &entry, const char *shown) {
    return shown != entry.name || catalog.areNames ? RowText(Name{shown}) : RowText(shown);
}

void writeEntries(const CatalogGroup &group) {
    gameNamesLength = 0;
    int32_t used = 0;
    if (current->aboveEntries) {
        entryItems[used++] = current->aboveEntries(group);
    }
    for (int32_t i = 0; i < entryCountOf(group); i++) {
        const CatalogEntry &entry = group.entries[i];
        const Item row = Action(textOf(*current, entry, nameOf(entry)), choose)
                             .with(&entry)
                             .needs(current->needs)
                             .id(rowIdOf(*current, entry))
                             .foundBy(current->usesFoundBy ? entry.foundBy : nullptr);
        entryItems[used++] = current->entryRow ? current->entryRow(row, entry) : row;
    }
}

void writeLabel(TextWriter &out, const CatalogGroup &group) {
    out.append(group.name, " (", group.entries.size(), ")");
}

void openGroupPage(const Page &page) {
    writeEntries(current->groups[static_cast<int32_t>(&page - groupPages)]);
}

} // namespace

void Catalog::openGroup(Page &page, int32_t group) const {
    current = this;
    page.items = itemsOf(groups[group]);
    page.picture = pictureOf;
    page.facts = writeFacts;
    writeEntries(groups[group]);
}

void Catalog::open(Page &page) const {
    current = this;
    int32_t used = 0;
    if (lastUsed) {
        const CatalogBranch own = {.groups = groups};
        lastUsed->writeRows({groupItems, LastUsed::rowCount}, *this, {&own, 1});
        used = LastUsed::rowCount;
        page.picture = [](const Item &item) {
            const bool isLastUsed = &item >= groupItems && &item < groupItems + LastUsed::rowCount;
            return isLastUsed && item.kind() == ItemKind::Action ? LastUsed::entryOf(item).picture : Texture{};
        };
        page.facts = [](PictureFacts &out, const Item &item) { /* only for a row with a picture */
                                                               if (current->factsOf) {
                                                                   current->factsOf(out, LastUsed::entryOf(item));
                                                               }
        };
    }
    if (above) {
        groupItems[used++] = *above;
    }
    for (int32_t i = 0; i < extra.size() && i < Catalog::mostExtra; i++) {
        groupItems[used++] = extra[i];
    }
    for (int32_t i = 0; i < groups.size() && i < mostGroups; i++) {
        const CatalogGroup &group = groups[i];
        TextWriter label(groupLabels[i]);
        writeLabel(label, group);
        groupPages[i] = {
            .title = group.name,
            .items = itemsOf(group),
            .opened = openGroupPage,
            .picture = pictureOf,
            .facts = writeFacts,
            .keepsRows = true,
        };
        const Item row = Submenu(groupLabels[i], groupPages[i]).icon(group.icon);
        groupItems[used++] = groupRow ? groupRow(row, group) : row;
    }
    page.items = {groupItems, used};
}

/* --- What was used last ---------------------------------------------------------------------- */

uint64_t LastUsed::at(int32_t place) const {
    const size_t first = static_cast<size_t>(place) * 2;
    return (static_cast<uint64_t>(numbers_[first]) << 32U) | numbers_[first + 1];
}

void LastUsed::add(const CatalogEntry &entry) {
    int32_t place = 0;
    while (place < most - 1 && at(place) != entry.id) {
        place++;
    }
    for (int32_t i = (place * 2) + 1; i > 1; i--) {
        numbers_[i] = numbers_[i - 2];
    }
    numbers_[0] = static_cast<uint32_t>(entry.id >> 32U);
    numbers_[1] = static_cast<uint32_t>(entry.id);
}

bool LastUsed::Row::find(uint64_t id, List<const CatalogBranch> branches) {
    for (const CatalogBranch &each : branches) {
        for (int32_t i = 0; i < each.groups.size(); i++) {
            const List<const CatalogEntry> entries = each.groups[i].entries;
            for (int32_t k = 0; k < entries.size(); k++) {
                if (entries[k].id == id) {
                    branch = each;
                    group = i;
                    entry = k;
                    return true;
                }
            }
        }
    }
    return false;
}

void LastUsed::writeWay(TextWriter &out, const Item &item) {
    const Row &row = item.context<Row>();
    if (row.branch.row) {
        RowIds().write(out, *row.branch.row);
        out.append(pathDivider);
    }
    char skipped[rowIdCapacity];
    RowIds groupIds;
    for (int32_t i = 0; i <= row.group; i++) {
        char label[rowIdCapacity];
        TextWriter group(label);
        writeLabel(group, row.branch.groups[i]);
        TextWriter other(skipped);
        groupIds.write(i == row.group ? out : other, Info(label, nullptr));
    }
    out.append(pathDivider);
    RowIds entryIds;
    for (int32_t i = 0; i <= row.entry; i++) {
        const CatalogEntry &entry = row.branch.groups[row.group].entries[i];
        TextWriter other(skipped);
        entryIds.write(i == row.entry ? out : other, Info(entry.name, nullptr).id(entry.rowId));
    }
}

void LastUsed::writeRows(List<Item> rows, const Catalog &catalog, List<const CatalogBranch> branches) {
    int32_t used = 0;
    for (int32_t place = 0; place < most; place++) {
        Row &row = rows_[used];
        if (at(place) == 0 || !row.find(at(place), branches)) {
            continue;
        }
        const CatalogEntry &entry = row.chosen();
        const char *const gameName = gameNameOf(catalog, entry);
        TextWriter(row.label).append(gameName ? gameName : entry.name, gameName ? noteOf(entry.name) : "");
        row.catalog = &catalog;
        rows[++used] = Action(textOf(catalog, entry, gameName ? gameName : entry.name).at(row.label),
                              [](const Item &item) {
                                  const Row &chosen = item.context<Row>();
                                  chosen.catalog->choose(chosen.chosen());
                              })
                           .with(&row)
                           .icon(row.branch.groups[row.group].icon)
                           .needs(catalog.needs)
                           .id(rowIdOf(catalog, entry))
                           .copyOf(writeWay);
    }
    rows[0] = used > 0 ? Section("Last used") : emptyRow;
    for (int32_t i = used + 1; i <= most; i++) {
        rows[i] = emptyRow;
    }
    rows[most + 1] = used > 0 ? Section("All") : emptyRow;
}

} // namespace ol
