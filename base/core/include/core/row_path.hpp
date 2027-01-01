#pragma once

#include "ol/menu.hpp"
#include "ol/text.hpp"

/*
 * Where a row is in the menu: the names of the rows that lead to it and its own, such as `player/god_mode`. See
 * row_id.hpp for the names. It stays the same when rows are added or moved, and in every language.
 */

namespace ol {

inline constexpr char pathDivider = '/';

/* Of a row, or of the page behind it. The first page has an empty one. */
struct RowPath {
    static constexpr size_t capacity = 256;

    char text[capacity] = {};

    constexpr RowPath() = default;
    explicit RowPath(const char *path) { TextWriter(text).append(path); }

    /* The same path with one more name. Empty when it gets too long. */
    [[nodiscard]] RowPath with(const char *name) const;

    /* Without its last name, and that name. */
    [[nodiscard]] RowPath parent() const;
    [[nodiscard]] const char *name() const;

    explicit operator bool() const { return text[0] != '\0'; }
    friend bool operator==(const RowPath &a, const RowPath &b) { return sameText(a.text, b.text); }
};

/* A list of them in one text, as the settings keep it. */
class RowPaths {
  public:
    static constexpr int32_t none = -1;

    template <size_t size>
    constexpr RowPaths(char (&text)[size], int32_t most) : text_(text), capacity_(size), most_(most) {}

    [[nodiscard]] int32_t size() const;
    [[nodiscard]] bool isFull() const { return size() >= most_; }
    [[nodiscard]] RowPath at(int32_t place) const;
    [[nodiscard]] int32_t find(const RowPath &path) const;
    [[nodiscard]] const char *text() const { return text_; }

    /* Returns false when there is no room. */
    bool insert(int32_t place, const RowPath &path);
    bool add(const RowPath &path) { return insert(size(), path); }
    void remove(int32_t place);

    /* Those in between make room. */
    void move(int32_t from, int32_t to);

  private:
    [[nodiscard]] size_t startOf(int32_t place) const;

    char *text_;
    size_t capacity_;
    int32_t most_;
};

/* Whether the page has the same rows each time, although it may have to be opened to have them. */
constexpr bool isSteady(const Page &page) {
    return !page.opened || page.keepsRows || page.hasFixedRows;
}

/* Whether it has them without being opened. What its rows show may be out of date then. */
constexpr bool hasSameRows(const Page &page) {
    return !page.opened || page.hasFixedRows;
}

struct FoundPage {
    static constexpr int32_t mostSteps = 9;

    const Page *page = nullptr; /* nullptr when it is not there any more */
    int32_t steps[mostSteps] = {};
    int32_t stepCount = 0;
    bool isSteady = true;  /* and all those on the way to it */
    bool isShared = false; /* it has to be opened again before one of its rows is used */
};

/* Goes to a page like the player would, but not on the screen. Some pages share the room for their rows, so the one on
 * the screen may have others afterwards: see ShownRows. */
FoundPage openPage(const char *path);

struct OpenedRow {
    FoundPage on;
    const Item *item = nullptr;

    explicit operator bool() const { return item != nullptr; }
};

/* The same for a row. */
OpenedRow openRow(const RowPath &path);

/* Adds the names of the rows that lead from one page to another to a path. Returns false when there is no way. It opens
 * no page, so it only goes through those that have their rows without that. */
bool appendWay(const Page &from, const Page &to, RowPath &path);

/* Whether the menu no longer has the row. False when a page on the way only gets its rows when it opens, as those may
 * be missing for now. Opens nothing, so it works before the game is ready. */
bool isGone(const RowPath &path);

/* Opens one page without the player seeing it. */
void openUnseen(const Page &page);

/* Whether that is happening. What the page has to say is not for the player then. */
bool isOpeningUnseen();

} // namespace ol
