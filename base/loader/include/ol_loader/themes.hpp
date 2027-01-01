#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "core/theme_box.hpp"
#include "ol_loader/process.hpp"

/* The themes that the player puts on the console: a folder for each, with a theme.toml and a header.png. Either may be
 * missing. What cannot be used is left out, with a line in the log. */

namespace ol::loader {

/* Fills in the list, sorted by name, and makes the folder for them if there is none. What a theme leaves out comes from
 * the text of the default one. */
void readThemes(const std::string &folder, std::string_view defaultText, ThemeBox &box);

/* Gives the core the header of the theme that it asks for. */
class ThemePictures {
  public:
    ThemePictures(const Process &process, uint64_t box, std::string folder)
        : process_(process), box_(box), folder_(std::move(folder)) {}

    void poll();

  private:
    Process process_;
    uint64_t box_;
    std::string folder_;
    uint32_t answered_ = 0;
};

} // namespace ol::loader
