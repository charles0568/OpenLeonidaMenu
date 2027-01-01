#include "ol_loader/languages.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

#include <sys/stat.h>

#include "ol/text.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/language_text.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

constexpr std::string_view ending = ".toml";
constexpr std::string_view english = "english";

bool isSame(std::string_view a, std::string_view b) {
    return !comesBefore(a, b) && !comesBefore(b, a);
}

/* The name of a language file without its ending, or empty for another file. */
std::string languageOf(const std::string &file) {
    const bool isOne = file.size() > ending.size() && isSame(file.substr(file.size() - ending.size()), ending);
    return isOne ? file.substr(0, file.size() - ending.size()) : "";
}

/* The file on the console, which may have its name in other case, or nothing. */
std::optional<std::string> findFile(const std::string &folder, std::string_view language) {
    for (const std::string &name : namesIn(folder)) {
        if (isSame(languageOf(name), language)) {
            return name;
        }
    }
    return std::nullopt;
}

std::optional<LanguageText> readLanguage(const std::string &folder, const std::string &file) {
    constexpr off_t mostBytes = 0x200000;
    constexpr size_t mostProblems = 8;
    const std::optional<std::string> text = readSmallFile(folder + "/" + file, mostBytes);
    if (!text) {
        log("languages: ", file, " is not used: it cannot be read or is larger than 2 MB");
        return std::nullopt;
    }
    LanguageText language = readLanguageText(*text);
    const std::vector<std::string> &problems = language.problems;
    for (size_t i = 0; i < std::min(problems.size(), mostProblems); i++) {
        log("languages: ", file, ", ", problems[i]);
    }
    if (problems.size() > mostProblems) {
        log("languages: ", file, " has ", problems.size() - mostProblems, " more lines that are not right");
    }
    return language;
}

LanguageName nameOf(const std::string &file, const LanguageText &language) {
    LanguageName out = {.letters = language.letters};
    copyText(out.file, file.c_str());
    copyText(out.name, language.name.empty() ? file.c_str() : language.name.c_str());
    return out;
}

void add(std::vector<LanguageName> &languages, const LanguageName &language) {
    const auto place =
        std::ranges::find_if(languages, [&](const LanguageName &other) { return isSame(other.file, language.file); });
    if (place != languages.end()) {
        *place = language;
    } else {
        languages.push_back(language);
    }
}

bool stands(const LanguageName &a, const LanguageName &b) {
    const bool isEnglish = isSame(a.file, english);
    return isEnglish != isSame(b.file, english) ? isEnglish : comesBefore(a.file, b.file);
}

} // namespace

void readLanguages(const std::string &folder, std::span<const BuiltInLanguage> builtIn, LanguageBox &box) {
    mkdir(folder.c_str(), 0777);
    std::vector<LanguageName> languages = {{.file = "english", .name = "English", .isAsInCode = 1}};
    for (const BuiltInLanguage &language : builtIn) {
        add(languages, language.about);
    }
    int32_t own = 0;
    for (const std::string &file : namesIn(folder)) {
        const std::string name = languageOf(file);
        if (name.empty()) {
            continue;
        }
        if (!isUsableName(name, LanguageName::fileSize)) {
            log("languages: a file is not used, as its name is too long or has special characters");
        } else if (const std::optional<LanguageText> language = readLanguage(folder, file)) {
            add(languages, nameOf(name, *language));
            own++;
        }
    }
    std::ranges::stable_sort(languages, stands);
    if (languages.size() > LanguageBox::most) {
        log("languages: there is only room for ", int32_t{LanguageBox::most});
        languages.resize(LanguageBox::most);
    }
    box.count = static_cast<int32_t>(languages.size());
    std::ranges::copy(languages, box.languages);
    log("languages: ", box.count, ", with ", own, " in ", folder);
}

std::vector<uint64_t> LanguageTexts::tableFor(const std::string &file) const {
    if (const std::optional<std::string> own = findFile(folder_, file)) {
        const std::optional<LanguageText> language = readLanguage(folder_, *own);
        return language ? tableOf(*language) : std::vector<uint64_t>();
    }
    const auto place = std::ranges::find_if(
        builtIn_, [&](const BuiltInLanguage &language) { return isSame(language.about.file, file); });
    return place != builtIn_.end() ? std::vector<uint64_t>(place->table.begin(), place->table.end())
                                   : std::vector<uint64_t>();
}

/* `wanted` comes last in the answer, and tells the core that the rest is there. */
void LanguageTexts::poll() {
    const uint32_t wanted = process_.read<uint32_t>(box_ + offsetof(LanguageBox, wanted)).value_or(answered_);
    if (wanted == answered_) {
        return;
    }
    answered_ = wanted;
    const uint32_t place = (wanted & LanguageBox::placeMask) - 1;
    if (place >= LanguageBox::most) {
        return;
    }
    std::optional<LanguageName> language =
        process_.read<LanguageName>(box_ + offsetof(LanguageBox, languages) + (place * sizeof(LanguageName)));
    if (!language) {
        return;
    }
    language->file[LanguageName::fileSize - 1] = '\0';
    const std::string file(language->file);
    const std::vector<uint64_t> table = tableFor(file);
    const std::span bytes(reinterpret_cast<const uint8_t *>(table.data()), table.size() * sizeof(uint64_t));
    const bool isInPlace = bytes.size() <= LanguageBox::tableSize &&
                           (bytes.empty() || process_.write(box_ + offsetof(LanguageBox, table), bytes));
    if (isInPlace) {
        log("languages: ", file, ", ", bytes.size(), " bytes");
    } else {
        log("languages: ", file, " is not used, as it has too many texts");
    }
    const uint64_t answer = box_ + offsetof(LanguageBox, answer);
    const LanguageBox::Answer header = {.size = isInPlace ? static_cast<uint32_t>(bytes.size()) : 0, .wanted = wanted};
    if (process_.write(answer, bytesOf(header).first(offsetof(LanguageBox::Answer, wanted)))) {
        static_cast<void>(process_.write(answer + offsetof(LanguageBox::Answer, wanted), bytesOf(wanted)));
    }
}

} // namespace ol::loader
