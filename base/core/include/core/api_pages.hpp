#pragma once

#include "core/api_box.hpp"
#include "core/json.hpp"
#include "core/nav.hpp"
#include "core/row_id.hpp"
#include "core/row_path.hpp"

/* Pages as other programs see them. */

namespace ol {

/* Goes there like openPage, but the page on the screen is not opened again, as that may look up its values. */
FoundPage openApiPage(const Navigation &navigation, const char *path);

/* Empty for the first page. Returns false for a page that no row leads to, such as what a search found. */
bool writePathOf(TextWriter &out, const Navigation &navigation);

/* Such as "toggle". */
const char *kindOf(const Item &item);

/* The fields that say what a row is and has. */
void writeRow(JsonWriter &json, const Page &page, const Item &item, const char *id, const char *path);
void writeValue(JsonWriter &json, const Item &item);

/* The title and the rows. `path` is nullptr for a page that no row leads to. */
void writePage(JsonWriter &json, const Page &page, const char *path);

/* What the player sees: the page, the row under the cursor and the buttons. */
void writeMenu(JsonWriter &json, const Navigation &navigation);
void writeSelected(JsonWriter &json, const Navigation &navigation);

/* The button that another program calls this, or 0. */
uint32_t buttonCalled(const char *name);

} // namespace ol
