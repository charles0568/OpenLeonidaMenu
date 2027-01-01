#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/theme_box.hpp"
#include "ol_loader/theme_text.hpp"

/* The folder of a theme, with a theme.toml and a header.png. The themes that come with the menu are read from the same
 * files as those that the player puts on the console. */

namespace ol::loader {

struct HeaderFile {
    std::vector<uint8_t>
        pixels; /* as the menu shows them, ThemeBox::headerWidth wide. Empty when there is no picture */
    int32_t lines = 0;
    std::string problem; /* why the file is not used */
};

class ThemeFolder {
  public:
    ThemeFolder(const std::string &folder, std::string name) : path_(folder + "/" + name), name_(std::move(name)) {}

    /* The name has to be the same after it was saved, and fit. */
    [[nodiscard]] bool hasUsableName() const;

    /* Either file may be missing, but not both. */
    [[nodiscard]] bool hasFiles() const;

    /* The problems tell the file. What it leaves out is as in the default theme. */
    [[nodiscard]] ThemeText readText(std::string_view defaultText) const;

    /* The bytes of the theme.toml, or nothing. */
    [[nodiscard]] std::optional<std::string> textBytes() const;

    /* The picture for a header of this height. The background (0xRRGGBB) shows where it is transparent. */
    [[nodiscard]] HeaderFile readHeader(int32_t height, uint32_t background) const;

  private:
    std::string path_;
    std::string name_;
};

} // namespace ol::loader
