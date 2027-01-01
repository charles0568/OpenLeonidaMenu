#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/language_box.hpp"
#include "ol_loader/process.hpp"

/* The languages of the menu: those that come with it, and a file for each that the player puts on the console. What
 * cannot be used is left out, with a line in the log. */

namespace ol::loader {

/* From menu/languages/, as gen_languages.cpp writes it into the generated header. */
struct BuiltInLanguage {
    LanguageName about;
    std::span<const uint64_t> table; /* from tableOf() */
};

/* Fills in the list, with English first and the others by their file, and makes the folder if there is none. A file of
 * the player takes the place of a built-in one with the same name. */
void readLanguages(const std::string &folder, std::span<const BuiltInLanguage> builtIn, LanguageBox &box);

/* Gives the core the texts of the language that it asks for. A file of the player is read each time, so that a
 * translator sees a change by choosing the language again. */
class LanguageTexts {
  public:
    LanguageTexts(const Process &process, uint64_t box, std::string folder, std::span<const BuiltInLanguage> builtIn)
        : process_(process), box_(box), folder_(std::move(folder)), builtIn_(builtIn) {}

    void poll();

  private:
    [[nodiscard]] std::vector<uint64_t> tableFor(const std::string &file) const;

    Process process_;
    uint64_t box_;
    std::string folder_;
    std::span<const BuiltInLanguage> builtIn_;
    uint32_t answered_ = 0;
};

} // namespace ol::loader
