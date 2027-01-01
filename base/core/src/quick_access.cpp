#include "core/shortcuts.hpp"

#include "core/row_id.hpp"
#include "core/used_last.hpp"

namespace ol {

namespace {

constexpr int32_t mostOwn = 40;
constexpr int32_t mostActive = 60;
constexpr int32_t mostUsed = 8;
constexpr int32_t mostRows = mostOwn + mostActive + mostUsed + 3; /* with two headings and a note */

char saved[4096];
RowPaths paths(saved, mostOwn);
bool wasStarted; /* so that the first rows do not come back after the player took them off */

char savedUses[mostUsed * RowPath::capacity];
RowPaths uses(savedUses, mostUsed);

constexpr Setting settings[] = {
    {"quick_access", saved},
    {"quick_access_started", wasStarted, false},
    {"used_last", savedUses},
};

enum class Group : uint8_t { Own, Active, Used };

RowCopy ownCopies[mostOwn];

RowCopy activeCopies[mostActive]; /* without a path for one that cannot be found again, such as of a person nearby */
int32_t activeCount;
bool areAllActive; /* or else there are more than fit */

RowCopy usedCopies[mostUsed];
int32_t usedCount;

/* What a row of the page shows. */
struct Shown {
    const RowCopy *copy = nullptr; /* nullptr for a heading or a note */
    Group group = Group::Own;
};

Item items[mostRows];
Shown shown[mostRows];
int32_t rowCount;

bool isKept; /* the lists stay as they are, as the player is on the page */
int32_t cursor;

void (*eachActive)(AddActiveRow add);

const Shown &shownBy(const Item &item) {
    return shown[&item - items];
}

/* --- What the lists have --------------------------------------------------------------------- */

const void *variableOf(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Toggle:
        return &item.toggle();
    case ItemKind::ToggleGroup:
        return static_cast<const void *>(item.switches().begin());
    case ItemKind::Number:
        return item.number().value;
    case ItemKind::Decimal:
        return item.decimal().value;
    case ItemKind::Choice:
        return item.choice().index;
    default:
        return nullptr;
    }
}

/* Some rows are on several pages. */
bool isListed(const Item &item) {
    const void *const variable = variableOf(item);
    for (int32_t i = 0; variable && i < activeCount; i++) {
        if (variableOf(activeCopies[i].item) == variable) {
            return true;
        }
    }
    return false;
}

RowPath pathOf(const Page &page, const Item &item) {
    static const Page *last; /* one page has several of them, one after the other */
    static RowPath way;
    if (activeCount == 0 || last != &page) {
        last = &page;
        way = {};
        if (!isSteady(page) || !appendWay(menuDefinition.firstPage, page, way)) {
            last = nullptr;
            return {};
        }
    }
    char id[rowIdCapacity];
    TextWriter out(id);
    writeRowId(out, page, item);
    return way.with(id);
}

void addActive(const Page &page, const Item &item) {
    if (isListed(item)) {
        return;
    }
    if (activeCount == mostActive) {
        areAllActive = false;
        return;
    }
    RowCopy &copy = activeCopies[activeCount];
    copy = {};
    copy.path = pathOf(page, item);
    copy.item = item.named(copy.label.copy(item.labelText()));
    copy.home = page.title;
    activeCount++;
}

void fillLists() {
    activeCount = 0;
    areAllActive = true;
    if (eachActive) {
        eachActive(addActive);
    }
    usedCount = uses.size();
    for (int32_t i = 0; i < usedCount; i++) {
        usedCopies[i] = {};
        usedCopies[i].path = uses.at(i);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

void addRow(const Item &item, const Shown &from) {
    items[rowCount] = item;
    shown[rowCount++] = from;
}

/* One that is not there now is left out. */
void addList(RowText heading, List<RowCopy> copies, Group group) {
    bool hasHeading = false;
    for (RowCopy &copy : copies) {
        if (copy.path) {
            copy.update(copy.path);
            if (!copy.isThere || (copy.own.item && !copy.own.item->isThere())) {
                continue;
            }
        }
        if (!hasHeading) {
            addRow(Section(heading), {.group = group});
            hasHeading = true;
        }
        addRow(copy.item, {.copy = &copy, .group = group});
    }
}

/* Where a row is now. One that left its list may be in another one, but the cursor only follows it there when the
 * player opens the page again. */
int32_t rowOf(const RowPath &path, Group group, int32_t before) {
    int32_t elsewhere = before;
    for (int32_t row = rowCount - 1; path && row >= 0; row--) {
        if (!shown[row].copy || shown[row].copy->path != path) {
            continue;
        }
        if (shown[row].group == group) {
            return row;
        }
        elsewhere = isKept ? before : row;
    }
    return elsewhere;
}

void fillPage(const Page & /*page*/) {
    const Shown before = cursor < rowCount ? shown[cursor] : Shown();
    const RowPath pathBefore = before.copy ? before.copy->path : RowPath();
    if (!isKept) {
        if (!isOpeningUnseen()) {
            endUse(); /* of a row on the page that the player comes from */
        }
        fillLists();
    }
    rowCount = 0;
    const int32_t ownCount = paths.size();
    for (int32_t i = 0; i < ownCount; i++) {
        ownCopies[i].update(paths.at(i));
        addRow(ownCopies[i].item, {.copy = &ownCopies[i]});
    }
    addList("On now", {activeCopies, activeCount}, Group::Active);
    if (!areAllActive) {
        addRow(Info("There are more: switch some off first", nullptr), {.group = Group::Active});
    }
    addList("Used last", {usedCopies, usedCount}, Group::Used);
    if (rowCount == 0) {
        addRow(Info("Triangle on any row adds it here", nullptr), {});
    }
    cursor = rowOf(pathBefore, before.group, cursor);
    quickAccessPage.items = {items, rowCount};
}

} // namespace

const Feature quickAccessFeature = {.settings = settings};

Page quickAccessPage = {
    .title = "Quick access",
    .opened = fillPage,
    .picture =
        [](const Item &item) {
            const RowCopy *const copy = shownBy(item).copy;
            return copy ? copy->picture : Texture{};
        },
    .home =
        [](const Item &item) {
            const RowCopy *const copy = shownBy(item).copy;
            return copy && copy->home ? copy->home : "";
        },
};

void startQuickAccessWith(List<const char *const> first) {
    if (wasStarted) {
        return;
    }
    wasStarted = true;
    for (const char *path : first) {
        if (path && paths.find(RowPath(path)) < 0) {
            paths.add(RowPath(path));
        }
    }
}

void showActiveRows(void (*each)(AddActiveRow add)) {
    eachActive = each;
}

RowPaths &quickAccessPaths() {
    return paths;
}

RowPaths &usedPaths() {
    return uses;
}

RowPath quickAccessPathOf(const Item &item) {
    const RowCopy *const copy = shownBy(item).copy;
    return copy ? copy->path : RowPath();
}

/* A page that only looks up values is not opened again, as the player may be changing one of them. */
PageRow openQuickAccessRow(const Item &item) {
    const RowCopy *const copy = shownBy(item).copy;
    if (!copy || !copy->isThere) {
        return {.page = &quickAccessPage, .item = &item};
    }
    if (copy->own.item) {
        return copy->own;
    }
    const OpenedRow found = openRow(copy->path);
    return found ? PageRow{.page = found.on.page, .item = found.item}
                 : PageRow{.page = &quickAccessPage, .item = &item};
}

/* With the menu closed the page is over, but one that was opened from it still needs the row that led there. */
void followQuickAccess(const Navigation &navigation) {
    isKept = false;
    const List<const Navigation::Level> levels = navigation.levels();
    for (int32_t i = 0; i < levels.size(); i++) {
        const bool isOnTop = i + 1 == levels.size();
        if (levels[i].page == &quickAccessPage && (navigation.isOpen() || !isOnTop)) {
            isKept = true;
            cursor = levels[i].cursor;
        }
    }
}

int32_t quickAccessCursor() {
    return cursor;
}

void resetQuickAccess() {
    isKept = false;
    cursor = 0;
    rowCount = 0;
    activeCount = 0;
    usedCount = 0;
    areAllActive = true;
    eachActive = nullptr;
}

} // namespace ol
