#include "ol_loader/themes.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include <sys/stat.h>

#include "ol/text.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/theme_folder.hpp"

namespace ol::loader {

namespace {

OwnTheme readTheme(const ThemeFolder &folder, const std::string &name, std::string_view defaultText) {
    constexpr size_t mostProblems = 8;
    const auto [look, problems, missing] = folder.readText(defaultText);
    for (size_t i = 0; i < std::min(problems.size(), mostProblems); i++) {
        log("themes: ", name, "/", problems[i]);
    }
    if (problems.size() > mostProblems) {
        log("themes: ", name, "/theme.toml has ", problems.size() - mostProblems, " more lines that are not right");
    }
    OwnTheme theme = {.name = {}, .look = look};
    copyText(theme.name, name.c_str());
    return theme;
}

} // namespace

void readThemes(const std::string &folder, std::string_view defaultText, ThemeBox &box) {
    mkdir(folder.c_str(), 0777);
    box.count = 0;
    for (const std::string &name : foldersIn(folder)) {
        const ThemeFolder files(folder, name);
        if (!files.hasUsableName()) {
            log("themes: a folder is not used, as its name is too long or has special characters");
        } else if (!files.hasFiles()) {
            log("themes: ", name, " has no theme.toml or header.png");
        } else if (box.count == ThemeBox::most) {
            log("themes: ", name, " is not used, there is only room for ", int32_t{ThemeBox::most});
        } else {
            box.themes[box.count++] = readTheme(files, name, defaultText);
        }
    }
    log("themes: ", box.count, " in ", folder);
}

/* `wanted` comes last in the answer, and tells the core that the rest is there. */
void ThemePictures::poll() {
    const uint32_t wanted = process_.read<uint32_t>(box_ + offsetof(ThemeBox, wanted)).value_or(answered_);
    if (wanted == answered_) {
        return;
    }
    answered_ = wanted;
    const uint32_t place = (wanted & ThemeBox::placeMask) - 1;
    if (place >= ThemeBox::most) {
        return;
    }
    std::optional<OwnTheme> theme =
        process_.read<OwnTheme>(box_ + offsetof(ThemeBox, themes) + (place * sizeof(OwnTheme)));
    if (!theme) {
        return;
    }
    theme->name[OwnTheme::nameSize - 1] = '\0';
    const Look &look = theme->look;
    const auto [pixels, lines, problem] =
        ThemeFolder(folder_, theme->name).readHeader(look.header.height, look.menu.background.from);
    if (!problem.empty()) {
        log("themes: ", static_cast<const char *>(theme->name), "/", problem);
    }
    const bool hasHeader = !pixels.empty() && process_.write(box_ + offsetof(ThemeBox, header), pixels);
    log("themes: ", static_cast<const char *>(theme->name), hasHeader ? " with its header" : " without a header");
    const uint64_t answer = box_ + offsetof(ThemeBox, answer);
    const ThemeBox::Answer header = {.hasHeader = hasHeader ? 1U : 0U, .headerLines = lines, .wanted = answered_};
    if (process_.write(answer, bytesOf(header).first(offsetof(ThemeBox::Answer, wanted)))) {
        static_cast<void>(process_.write(answer + offsetof(ThemeBox::Answer, wanted), bytesOf(wanted)));
    }
}

} // namespace ol::loader
