#include "core/origin.hpp"

#include "core/search.hpp"
#include "core/shortcuts.hpp"

namespace ol {

bool hasRowsOfOthers(const Page &page) {
    return isSearchPage(page) || &page == &quickAccessPage;
}

PageRow openOriginOf(const Page &page, const Item &item) {
    if (isSearchPage(page)) {
        return openFound(item);
    }
    return &page == &quickAccessPage ? openQuickAccessRow(item) : PageRow{.page = &page, .item = &item};
}

bool hasOrigin(const Page &page, const Item &item) {
    if (isSearchPage(page)) {
        return canBeLocated(item);
    }
    return &page == &quickAccessPage && quickAccessPathOf(item);
}

RowPath originPathOf(const Page &page, const Item &item) {
    if (isSearchPage(page)) {
        return pathOfFound(item);
    }
    return &page == &quickAccessPage ? quickAccessPathOf(item) : RowPath();
}

} // namespace ol
