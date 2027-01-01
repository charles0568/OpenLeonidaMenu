#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

/* The part of TOML that themes and languages need: [sections] with `name = value` lines, where a value is a text in
 * quotes, a whole number, true or false, or a list of texts on the same line. A name with spaces or other signs needs
 * quotes too. */

namespace ol::loader {

using TomlValue = std::variant<std::string, int64_t, bool, std::vector<std::string>>;

struct TomlLine {
    std::string section; /* empty above the first one */
    std::string name;
    TomlValue value;
    int32_t number = 0; /* from 1 */
};

struct TomlProblem {
    int32_t line = 0;
    std::string text;
};

struct TomlFile {
    std::vector<TomlLine> lines;
    std::vector<TomlProblem> problems; /* the lines that say nothing */

    /* nullptr when it is not there. */
    [[nodiscard]] const TomlLine *find(std::string_view section, std::string_view name) const;
};

TomlFile readToml(std::string_view text);

/* A part of the file as a line of the log can show it: in quotes, and cut when it is long. */
std::string excerpt(std::string_view text);

} // namespace ol::loader
