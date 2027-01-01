#pragma once

#include "core/row_path.hpp"

/* Some pages have rows of others, which work there as on their own page: what a search found, and quick access. */

namespace ol {

/* A row and the page that it is on. */
struct PageRow {
    const Page *page;
    const Item *item;
};

/* Whether the rows of this page belong to others. */
bool hasRowsOfOthers(const Page &page);

/* The row on its own page, for one that is about to be used. Some pages share the room for their rows, so they are
 * opened again first. Any other row is on its own page already. */
PageRow openOriginOf(const Page &page, const Item &item);

/* Whether a row of a page with rows of others has a place of its own in the menu, which the player can go to. It may be
 * gone by now. */
bool hasOrigin(const Page &page, const Item &item);

/* Where the own row is, or empty when nothing leads there. For a page with rows of others. */
RowPath originPathOf(const Page &page, const Item &item);

} // namespace ol
