#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ol/look.hpp"

namespace ol::loader {

struct ThemeText {
    Look look;
    std::vector<std::string> problems; /* with their lines, in the order of the file */
    std::vector<std::string> missing;  /* what neither of the files says */
};

/*
 * Reads a theme.toml. What it leaves out comes from that of the default theme, but with the colors and fonts that this
 * one gives to the names. So a theme with nothing but [colors] looks like the default one in other colors. A line that
 * cannot be used is one of the problems, and counts as left out.
 */
ThemeText readThemeText(std::string_view text, std::string_view defaultText);

} // namespace ol::loader
