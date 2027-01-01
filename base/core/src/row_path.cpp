#include "core/row_path.hpp"

#include "core/origin.hpp"
#include "core/row_id.hpp"
#include "ol/feature.hpp"

namespace ol {

namespace {

constexpr char listDivider = '|';

bool opensUnseen;

/* Takes the first name off a path. Returns false for one that is empty or too long. */
bool takeName(const char *&path, char (&name)[rowIdCapacity]) {
    TextWriter out(name);
    while (*path != '\0' && *path != pathDivider) {
        out.append(*path++);
    }
    if (*path == pathDivider) {
        path++;
    }
    return out.length() > 0 && !out.isFull();
}

/* Finds the rows that lead from one page to another. */
class WayFinder {
  public:
    explicit WayFinder(const Page &wanted) : wanted_(wanted) {}

    /* Adds their names to the path. Returns false when there is no way. */
    bool follow(const Page &from, RowPath &path) {
        if (!visit(from, 0)) {
            return false;
        }
        for (int32_t i = 0; i < depth_; i++) {
            char id[rowIdCapacity];
            TextWriter out(id);
            writeRowId(out, *pages_[i], *rows_[i]);
            path = path.with(id);
        }
        return depth_ == 0 || path;
    }

  private:
    // NOLINTNEXTLINE(misc-no-recursion): never deeper than mostSteps
    bool visit(const Page &page, int32_t depth) {
        if (&page == &wanted_) {
            depth_ = depth;
            return true;
        }
        if (depth == FoundPage::mostSteps || isOnWay(page, depth)) {
            return false;
        }
        pages_[depth] = &page;
        for (const Item &item : page.items) {
            const bool leadsOn = item.kind() == ItemKind::Submenu && item.isAvailable() &&
                                 (&item.page() == &wanted_ || !item.page().opened || item.page().hasFixedRows);
            if (leadsOn) {
                rows_[depth] = &item;
                if (visit(item.page(), depth + 1)) {
                    return true;
                }
            }
        }
        return false;
    }

    /* Some pages lead back to others. */
    [[nodiscard]] bool isOnWay(const Page &page, int32_t depth) const {
        for (int32_t i = 0; i < depth; i++) {
            if (pages_[i] == &page) {
                return true;
            }
        }
        return false;
    }

    const Page &wanted_;
    const Page *pages_[FoundPage::mostSteps] = {};
    const Item *rows_[FoundPage::mostSteps] = {};
    int32_t depth_ = 0;
};

} // namespace

RowPath RowPath::with(const char *name) const {
    RowPath longer;
    TextWriter out(longer.text);
    out.append(text);
    if (*this) {
        out.append(pathDivider);
    }
    out.append(name);
    return out.isFull() ? RowPath() : longer;
}

const char *RowPath::name() const {
    const char *last = text;
    for (const char *at = text; *at != '\0'; at++) {
        if (*at == pathDivider) {
            last = at + 1;
        }
    }
    return last;
}

RowPath RowPath::parent() const {
    RowPath shorter = *this;
    const auto length = static_cast<size_t>(name() - text);
    shorter.text[length > 0 ? length - 1 : 0] = '\0';
    return shorter;
}

/* The end of the text for a place behind the last one. */
size_t RowPaths::startOf(int32_t place) const {
    size_t at = 0;
    while (place > 0 && text_[at] != '\0') {
        place -= text_[at++] == listDivider ? 1 : 0;
    }
    return at;
}

int32_t RowPaths::size() const {
    int32_t dividers = 0;
    for (const char *at = text_; *at != '\0'; at++) {
        dividers += *at == listDivider ? 1 : 0;
    }
    return text_[0] == '\0' ? 0 : dividers + 1;
}

RowPath RowPaths::at(int32_t place) const {
    RowPath path;
    TextWriter out(path.text);
    for (size_t at = startOf(place); text_[at] != '\0' && text_[at] != listDivider; at++) {
        out.append(text_[at]);
    }
    return path;
}

int32_t RowPaths::find(const RowPath &path) const {
    const int32_t count = size();
    for (int32_t i = 0; i < count; i++) {
        if (at(i) == path) {
            return i;
        }
    }
    return none;
}

bool RowPaths::insert(int32_t place, const RowPath &path) {
    const size_t used = textLength(text_);
    const size_t added = textLength(path.text) + (used > 0 ? 1 : 0);
    if (!path || isFull() || used + added >= capacity_) {
        return false;
    }
    const bool isLast = place >= size();
    const size_t start = isLast ? used : startOf(place);
    __builtin_memmove(&text_[start + added], &text_[start], used - start + 1);
    size_t at = start;
    if (isLast && used > 0) {
        text_[at++] = listDivider;
    }
    for (const char *from = path.text; *from != '\0'; from++) {
        text_[at++] = *from;
    }
    if (!isLast) {
        text_[at] = listDivider;
    }
    return true;
}

void RowPaths::remove(int32_t place) {
    const int32_t count = size();
    if (place < 0 || place >= count) {
        return;
    }
    const size_t used = textLength(text_);
    const bool isLast = place == count - 1;
    size_t start = startOf(place);
    const size_t end = isLast ? used : startOf(place + 1);
    if (isLast && start > 0) {
        start--; /* the divider before it */
    }
    __builtin_memmove(&text_[start], &text_[end], used - end + 1);
}

void RowPaths::move(int32_t from, int32_t to) {
    const int32_t count = size();
    if (from == to || from < 0 || from >= count || to < 0 || to >= count) {
        return;
    }
    const RowPath path = at(from);
    remove(from);
    insert(to, path);
}

bool appendWay(const Page &from, const Page &to, RowPath &path) {
    return WayFinder(to).follow(from, path);
}

bool isOpeningUnseen() {
    return opensUnseen;
}

void openUnseen(const Page &page) {
    if (page.opened) {
        const bool before = opensUnseen;
        opensUnseen = true;
        page.opened(page);
        opensUnseen = before;
    }
}

FoundPage openPage(const char *path) {
    FoundPage found = {.page = &menuDefinition.firstPage};
    while (true) {
        const Page &page = *found.page;
        openUnseen(page);
        found.isSteady = found.isSteady && isSteady(page);
        found.isShared = found.isShared || page.keepsRows;
        if (*path == '\0') {
            return found;
        }
        char name[rowIdCapacity];
        const Item *const row = takeName(path, name) ? findRowById(page, name) : nullptr;
        if (!row || row->kind() != ItemKind::Submenu || !row->isAvailable() ||
            found.stepCount == FoundPage::mostSteps) {
            return {};
        }
        found.steps[found.stepCount++] = static_cast<int32_t>(row - page.items.begin());
        found.page = &openOriginOf(page, *row).item->page();
    }
}

bool isGone(const RowPath &path) {
    const Page *page = &menuDefinition.firstPage;
    const char *rest = path.text;
    while (!page->opened) {
        char name[rowIdCapacity];
        const Item *const row = takeName(rest, name) ? findRowById(*page, name) : nullptr;
        if (!row) {
            return true;
        }
        if (*rest == '\0') {
            return false;
        }
        if (row->kind() != ItemKind::Submenu) {
            return true;
        }
        page = &row->page();
    }
    return false;
}

OpenedRow openRow(const RowPath &path) {
    OpenedRow found = {.on = openPage(path.parent().text)};
    if (path && found.on.page) {
        found.item = findRowById(*found.on.page, path.name());
    }
    return found;
}

} // namespace ol
