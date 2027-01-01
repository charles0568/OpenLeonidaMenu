#include "ol/overlay.hpp"
#include "ol/theme.hpp"

namespace ol {

const char *const fontNames[] = {
    "Of the theme", "Condensed", "Regular",  "Bold",        "Sans",  "Sans bold",
    "Book",         "Machine",   "Headline", "Handwriting", nullptr,
};

static_assert(count(fontNames) == static_cast<int32_t>(TextFont::Handwriting) + 3, "every font needs a name");

} // namespace ol
