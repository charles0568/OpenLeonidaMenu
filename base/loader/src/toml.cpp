#include "ol_loader/toml.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <set>
#include <utility>

#include "ol/text.hpp"

namespace ol::loader {

namespace {

constexpr std::string_view blanks = " \t\r";

std::string_view trimmed(std::string_view text) {
    const size_t start = text.find_first_not_of(blanks);
    return start == std::string_view::npos ? std::string_view{}
                                           : text.substr(start, text.find_last_not_of(blanks) - start + 1);
}

/* Whether nothing but a comment is left. */
bool isDone(std::string_view text) {
    const std::string_view rest = trimmed(text);
    return rest.empty() || rest.starts_with('#');
}

bool isName(std::string_view text, bool mayHaveDots) {
    return !text.empty() && std::ranges::all_of(text, [mayHaveDots](char letter) {
        return std::isalnum(static_cast<uint8_t>(letter)) != 0 || letter == '_' || letter == '-' ||
               (mayHaveDots && letter == '.');
    });
}

/* Takes a text in quotes from the start of what is left. Between double ones, \" and \\ stand for " and \. */
std::optional<std::string> takeText(std::string_view &rest) {
    if (!rest.starts_with('"') && !rest.starts_with('\'')) {
        return std::nullopt;
    }
    const char quote = rest.front();
    std::string text;
    for (size_t i = 1; i < rest.size(); i++) {
        if (rest[i] == quote) {
            rest = trimmed(rest.substr(i + 1));
            return text;
        }
        if (rest[i] != '\\' || quote == '\'') {
            text += rest[i];
        } else if (i++; i < rest.size() && (rest[i] == '"' || rest[i] == '\\')) {
            text += rest[i];
        } else {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

/* The name before a =, and nothing behind it. */
std::optional<std::string> takeName(std::string_view &rest) {
    if (std::optional<std::string> text = takeText(rest)) {
        const bool hasSign = rest.starts_with('=');
        rest = hasSign ? trimmed(rest.substr(1)) : rest;
        return hasSign ? text : std::nullopt;
    }
    const size_t sign = rest.find('=');
    const std::string name(trimmed(rest.substr(0, sign)));
    if (sign == std::string_view::npos || !isName(name, false)) {
        return std::nullopt;
    }
    rest = trimmed(rest.substr(sign + 1));
    return name;
}

/* The same for a list. The last text may have a comma behind it. */
std::optional<std::vector<std::string>> takeList(std::string_view &rest) {
    std::vector<std::string> list;
    rest = trimmed(rest.substr(1));
    while (!rest.starts_with(']')) {
        std::optional<std::string> text = takeText(rest);
        if (!text || (!rest.starts_with(',') && !rest.starts_with(']'))) {
            return std::nullopt;
        }
        list.push_back(std::move(*text));
        rest = rest.starts_with(',') ? trimmed(rest.substr(1)) : rest;
    }
    rest.remove_prefix(1);
    return list;
}

template <typename T> std::optional<TomlValue> whole(const std::optional<T> &value, std::string_view rest) {
    return value && isDone(rest) ? std::optional<TomlValue>(*value) : std::nullopt;
}

std::optional<TomlValue> valueIn(std::string_view text) {
    if (text.starts_with('"') || text.starts_with('\'')) {
        const std::optional<std::string> value = takeText(text);
        return whole(value, text);
    }
    if (text.starts_with('[')) {
        const std::optional<std::vector<std::string>> value = takeList(text);
        return whole(value, text);
    }
    const std::string_view word = trimmed(text.substr(0, text.find('#')));
    if (word == "true" || word == "false") {
        return word == "true";
    }
    int64_t number = 0;
    return parseInteger(word.data(), word.size(), number) ? std::optional<TomlValue>(number) : std::nullopt;
}

class TomlReader {
  public:
    /* Returns the problem, or nothing. */
    std::string read(std::string_view line, int32_t number) {
        return line.starts_with('[') ? readSection(line) : readValue(line, number);
    }

    [[nodiscard]] std::vector<TomlLine> &lines() { return file_.lines; }

  private:
    std::string readSection(std::string_view line) {
        const size_t end = line.find(']');
        const std::string_view name = trimmed(line.substr(1, end == std::string_view::npos ? end : end - 1));
        if (end == std::string_view::npos || !isName(name, true) || !isDone(line.substr(end + 1))) {
            return excerpt(line) + " is not like [section]";
        }
        section_ = name;
        const bool isNew = std::ranges::find(sections_, name) == sections_.end();
        sections_.emplace_back(name);
        return isNew ? std::string() : "[" + section_ + "] is there already";
    }

    std::string readValue(std::string_view line, int32_t number) {
        std::string_view text = line;
        std::optional<std::string> name = takeName(text);
        if (!name) {
            return excerpt(line) + " is not like name = value";
        }
        if (names_.contains({section_, *name})) {
            return excerpt(*name) + " is there already";
        }
        std::optional<TomlValue> value = valueIn(text);
        if (!value) {
            return excerpt(text) + " cannot be read; colours and words need quotes, such as \"#E8705A\"";
        }
        names_.emplace(section_, *name);
        file_.lines.push_back(
            {.section = section_, .name = std::move(*name), .value = std::move(*value), .number = number});
        return {};
    }

    TomlFile file_;
    std::string section_;
    std::vector<std::string> sections_;
    std::set<std::pair<std::string, std::string>> names_; /* with their sections */
};

} // namespace

const TomlLine *TomlFile::find(std::string_view section, std::string_view name) const {
    const auto line = std::ranges::find_if(
        lines, [&](const TomlLine &other) { return other.section == section && other.name == name; });
    return line != lines.end() ? &*line : nullptr;
}

TomlFile readToml(std::string_view text) {
    constexpr std::string_view mark = "\xef\xbb\xbf"; /* some editors put it at the start */
    text.remove_prefix(text.starts_with(mark) ? mark.size() : 0);
    TomlReader reader;
    std::vector<TomlProblem> problems;
    for (int32_t number = 1; !text.empty(); number++) {
        const size_t end = std::min(text.find('\n'), text.size());
        const std::string_view line = trimmed(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        if (isDone(line)) {
            continue;
        }
        if (std::string problem = reader.read(line, number); !problem.empty()) {
            problems.push_back({.line = number, .text = std::move(problem)});
        }
    }
    return {.lines = std::move(reader.lines()), .problems = std::move(problems)};
}

std::string excerpt(std::string_view text) {
    char part[40];
    copyText(part, sizeof part, text.data(), text.size());
    return '"' + std::string(part) + '"';
}

} // namespace ol::loader
