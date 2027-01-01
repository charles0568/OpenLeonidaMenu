#include "core/used_last.hpp"

#include "core/question.hpp"
#include "core/shortcuts.hpp"
#include "ol/quick_wheel.hpp"

namespace ol {

namespace {

/* A number or a choice that the player is changing on a page. */
struct Change {
    RowPath path;
    const Page *page = nullptr; /* nullptr for none */
    int32_t row = 0;
    uint32_t before = 0; /* see hashOfValue */
    uint32_t now = 0;

    [[nodiscard]] bool isUnderCursorOf(const Navigation &navigation) const {
        const Navigation::Level &level = navigation.top();
        return navigation.isOpen() && level.page == page && level.cursor == row;
    }
};

Change change;

} // namespace

RowPath usedPathOf(const RowPath &path, const PageRow &row) {
    if (!path || row.page == &hotkeysPage || row.page == &quickWheelPage) {
        return {};
    }
    const TextFunction writeWay = row.item->addedItem();
    if (!writeWay) {
        return path;
    }
    char way[RowPath::capacity];
    TextWriter out(way);
    writeWay(out, *row.item);
    return path.parent().with(way);
}

void noteUse(const RowPath &path) {
    if (!path || !isInMenu(quickAccessFeature)) {
        return;
    }
    if (isQuestionAsked()) {
        noteUseAfterYes(path);
        return;
    }
    RowPaths &paths = usedPaths();
    paths.remove(paths.find(path));
    if (paths.isFull()) {
        paths.remove(paths.size() - 1);
    }
    paths.insert(0, path);
}

void noteUses(const Navigation &navigation, const NavigationEvents &events) {
    if (change.page && !change.isUnderCursorOf(navigation)) {
        endUse();
    }
    if (events.acted || (events.changed && events.isSwitch)) {
        noteUse(events.path);
    } else if (events.changed) {
        if (!change.page) {
            change = {.path = events.path, .page = events.page, .row = events.row, .before = events.valueBefore};
        }
        change.now = events.valueAfter;
    }
}

void endUse() {
    if (change.page && change.now != change.before) {
        noteUse(change.path);
    }
    change = {};
}

void resetUses() {
    change = {};
}

} // namespace ol
