#include "ol_loader/theme_folder.hpp"

#include "ol/text.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/picture_fit.hpp"
#include "ol_loader/png_reader.hpp"

namespace ol::loader {

namespace {

constexpr const char *textFile = "theme.toml";
constexpr const char *headerFile = "header.png";

/* The path of a file in a folder, or nothing. */
std::optional<std::string> findFile(const std::string &folder, std::string_view file) {
    for (const std::string &name : namesIn(folder)) {
        if (!comesBefore(name, file) && !comesBefore(file, name)) {
            return folder + "/" + name;
        }
    }
    return std::nullopt;
}

HeaderFile unused(const std::string &problem) {
    return {.problem = std::string(headerFile) + " is not used: " + problem};
}

} // namespace

bool ThemeFolder::hasUsableName() const {
    return isUsableName(name_, OwnTheme::nameSize);
}

bool ThemeFolder::hasFiles() const {
    return findFile(path_, textFile) || findFile(path_, headerFile);
}

std::optional<std::string> ThemeFolder::textBytes() const {
    constexpr off_t mostBytes = 0x10000;
    const std::optional<std::string> path = findFile(path_, textFile);
    return path ? readSmallFile(*path, mostBytes) : std::nullopt;
}

ThemeText ThemeFolder::readText(std::string_view defaultText) const {
    const std::optional<std::string> text = textBytes();
    ThemeText out = readThemeText(text.value_or(""), defaultText);
    for (std::string &problem : out.problems) {
        problem.insert(0, std::string(textFile) + ", ");
    }
    if (!text && findFile(path_, textFile)) {
        out.problems.push_back(std::string(textFile) + " is not used: it cannot be read or is too large");
    }
    return out;
}

HeaderFile ThemeFolder::readHeader(int32_t height, uint32_t background) const {
    constexpr off_t mostBytes = 0x800000;
    const std::optional<std::string> path = findFile(path_, headerFile);
    if (!path) {
        return {};
    }
    const std::optional<std::string> bytes = readSmallFile(*path, mostBytes);
    if (!bytes) {
        return unused("it cannot be read or is larger than 8 MB");
    }
    const PictureFile file = readPng({reinterpret_cast<const uint8_t *>(bytes->data()), bytes->size()});
    if (file.problem) {
        return unused(file.problem);
    }
    const int32_t lines = ThemeBox::headerLines(height);
    return {
        .pixels = fitPicture(file.image, ThemeBox::headerWidth, static_cast<uint32_t>(lines), background),
        .lines = lines,
    };
}

} // namespace ol::loader
