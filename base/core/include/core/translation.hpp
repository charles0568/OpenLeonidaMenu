#pragma once

#include "core/text_key.hpp"
#include "ol/types.hpp"

/* The texts of one language, as the loader makes them from its file. */

namespace ol {

/* The start of a table. Behind it come the keys in order, the contexts, the place of the text for each key, and the
 * texts, each with a zero at its end. */
struct TranslationHeader {
    uint32_t keyCount;
    uint32_t contextCount;
    uint32_t textSize;
    uint32_t unused;
};

class Translation {
  public:
    constexpr Translation() = default;

    /* Empty when the table is not whole. It has to start at an address for uint64_t. */
    static Translation in(const uint8_t *table, size_t size);

    [[nodiscard]] bool isEmpty() const { return keys_.size() == 0; }

    [[nodiscard]] bool hasContexts() const { return contexts_.size() > 0; }

    /* Whether some texts are only for this place, from hashOfContext(). */
    [[nodiscard]] bool hasContext(TextContext context) const;

    /* nullptr when there is none. */
    [[nodiscard]] const char *find(uint64_t key) const;

  private:
    List<const uint64_t> keys_;
    List<const uint64_t> contexts_;
    const uint32_t *places_ = nullptr;
    const char *texts_ = nullptr;
    uint32_t textSize_ = 0;
};

/* What ShownWriter uses from now on, or nullptr for the texts in the code. It has to stay where it is until some frames
 * after another one took its place, as the render thread may be reading it. */
void useTranslation(const Translation *translation);
const Translation *currentTranslation();

/* Whether it has a section [texts.names], for what is a Name. */
bool hasOwnNames();

/* The section that has the texts for a page only: its name is the title of the page as an id, such as "tattoo_area".
 * None when the language has none. */
TextContext contextOf(const char *title);

} // namespace ol
