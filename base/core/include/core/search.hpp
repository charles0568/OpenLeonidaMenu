#pragma once

#include "core/origin.hpp"

namespace ol {

/* Finds the rows that have all words of the text in their label or in what they are also found by (Item::foundBy), on
 * a page and on the pages below it. When a word of the text is a whole word of the latter, such as a make, the rows
 * that have such words come first. Returns a page with those rows, which work there as they do on their own page. A
 * search from that page starts where the last one did. */
const Page &search(const Page &page, const char *text);

/* Whether it is the page with the results, whose rows are those of others: see origin.hpp. */
bool isSearchPage(const Page &page);
PageRow openFound(const Item &item);
RowPath pathOfFound(const Item &item);
bool canBeLocated(const Item &item); /* or else it has no such path */

/* The last text that was searched for. */
const char *lastSearch();

} // namespace ol
