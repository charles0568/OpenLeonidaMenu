#pragma once

#include "ol/menu.hpp"
#include "ol/text.hpp"

/*
 * Names for the rows that other programs use, such as `god_mode` for "God mode". They come from the label, so they stay
 * the same when rows are added or moved on their page. A row can have one that its label does not change: see Item::id.
 */

namespace ol {

inline constexpr size_t rowIdCapacity = 64;

/* Rows of a page that would have the same one get a number, such as `reset_2`. The item has to be one of the page's
 * own, not a copy. */
void writeRowId(TextWriter &out, const Page &page, const Item &item);

/* The same way of writing for any other name, such as the title of a page. */
void writeNameAsId(TextWriter &out, const char *text);

/* Or nullptr. Headings are never found. */
const Item *findRowById(const Page &page, const char *id);

/* The same for all rows of a page one after the other, without looking at those before each time. Only one can be in
 * use at a time. */
class RowIds {
  public:
    /* Call it for each row but the headings, in order. */
    void write(TextWriter &out, const Item &item);

  private:
    [[nodiscard]] bool isGiven(uint32_t hash) const;

    int32_t size_ = 0;
};

} // namespace ol
