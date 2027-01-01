#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/language_box.hpp"

/* What a file in menu/languages/ says. The languages that come with the menu are read by the same code as those that
 * the player puts on the console. */

namespace ol::loader {

struct TranslatedText {
    std::string section; /* the id of the only page that it is for, or empty */
    std::string english;
    std::string shown;
};

struct LanguageText {
    std::string name; /* empty when the file does not say it */
    Letters letters = Letters::European;
    std::vector<TranslatedText> texts; /* only those that differ from the text in the code */
    std::vector<std::string> problems; /* with their lines, in the order of the file */
};

/*
 * Reads a language file:
 *
 *     name = "Español"
 *
 *     [texts]
 *     "Door {1}" = "Puerta {1}"
 *
 *     [texts.tattoo_area]      # only on this page
 *     "Back" = "Espalda"
 *
 * A line that cannot be used is one of the problems, and shows the English text. So does one that is empty.
 */
LanguageText readLanguageText(std::string_view text);

/* For the core, which reads it with Translation. Empty when no text differs. */
std::vector<uint64_t> tableOf(const LanguageText &language);

} // namespace ol::loader
