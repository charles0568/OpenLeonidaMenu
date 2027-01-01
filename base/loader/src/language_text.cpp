#include "ol_loader/language_text.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <set>
#include <span>

#include "core/explanation.hpp"
#include "core/text_key.hpp"
#include "core/translation.hpp"
#include "ol/text.hpp"
#include "ol_loader/toml.hpp"

namespace ol::loader {

namespace {

constexpr std::string_view textsSection = "texts";

struct LettersName {
    std::string_view name;
    Letters letters;
};

constexpr LettersName lettersNames[] = {
    {.name = "chinese", .letters = Letters::Chinese},
    {.name = "japanese", .letters = Letters::Japanese},
    {.name = "korean", .letters = Letters::Korean},
};

bool isUtf8(std::string_view text) {
    while (!text.empty()) {
        const auto first = static_cast<uint8_t>(text.front());
        const size_t size = first < 0x80 ? 1 : first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
        const bool isStart = first < 0x80 || (first >= 0xC2 && first < 0xF5);
        if (!isStart || text.size() < size || !std::ranges::all_of(text.substr(1, size - 1), [](char letter) {
                return (static_cast<uint8_t>(letter) & 0xC0U) == 0x80U;
            })) {
            return false;
        }
        text.remove_prefix(size);
    }
    return true;
}

/* The numbers of {1}, {2} and so on. */
std::set<int32_t> partsOf(const std::string &text) {
    std::set<int32_t> parts;
    for (size_t i = 0; i < text.size(); i++) {
        if (const int32_t part = partAt(&text[i]); part != 0) {
            parts.insert(part);
        }
    }
    return parts;
}

/* What stands between two ~, such as the b of ~b~. The game reads it as a colour, a line break or a button. */
std::vector<std::string> gameCodesOf(const std::string &text) {
    std::vector<std::string> codes;
    for (size_t start = text.find('~'); start != std::string::npos;) {
        const size_t end = text.find('~', start + 1);
        codes.push_back(text.substr(start, end == std::string::npos ? end : end - start + 1));
        start = end == std::string::npos ? end : text.find('~', end + 1);
    }
    std::ranges::sort(codes);
    return codes;
}

/* Returns the problem, or nothing. */
std::string problemOf(const TranslatedText &text) {
    if (!isUtf8(text.english) || !isUtf8(text.shown)) {
        return "is not in UTF-8: save the file with that encoding";
    }
    if (NumbersOf(text.english.c_str()).count() > 0) {
        return "has a number, which has to be {1}";
    }
    if (!std::ranges::includes(partsOf(text.english), partsOf(text.shown))) {
        return "has a {} that the English text does not have";
    }
    if (gameCodesOf(text.english) != gameCodesOf(text.shown)) {
        return "needs the same ~ signs as the English text, with the same between them";
    }
    if (text.shown.size() >= explanationCapacity) {
        return "is too long";
    }
    return {};
}

class LanguageReader {
  public:
    explicit LanguageReader(const TomlFile &file) {
        for (const TomlProblem &problem : file.problems) {
            addProblem(problem.line, problem.text);
        }
        for (const TomlLine &line : file.lines) {
            const auto *const value = std::get_if<std::string>(&line.value);
            if (!value) {
                addProblem(line.number, excerpt(line.name) + " needs a text in quotes");
            } else if (line.section.empty()) {
                readField(line, *value);
            } else {
                readTranslation(line, *value);
            }
        }
        std::ranges::stable_sort(problems_, {}, &NumberedProblem::line);
    }

    [[nodiscard]] LanguageText take() {
        if (!hasLetters_) {
            language_.letters = lettersOf(language_.name.c_str());
        }
        discardSame();
        for (NumberedProblem &problem : problems_) {
            language_.problems.push_back("line " + std::to_string(problem.line) + ": " + problem.text);
        }
        return std::move(language_);
    }

  private:
    struct NumberedProblem {
        int32_t line = 0;
        std::string text;
    };

    void addProblem(int32_t line, std::string text) { problems_.push_back({.line = line, .text = std::move(text)}); }

    void readField(const TomlLine &line, const std::string &value) {
        if (line.name == "name") {
            if (value.size() >= LanguageName::nameSize || !isUtf8(value)) {
                addProblem(line.number, "the name is too long or not in UTF-8");
            } else {
                language_.name = value;
            }
        } else if (line.name == "letters") {
            const auto *const found = std::ranges::find(lettersNames, value, &LettersName::name);
            if (found == std::end(lettersNames)) {
                addProblem(line.number, "letters is \"chinese\", \"japanese\" or \"korean\", or left out for others");
            } else {
                language_.letters = found->letters;
                hasLetters_ = true;
            }
        } else {
            addProblem(line.number, excerpt(line.name) + " is not known here: the texts come below [texts]");
        }
    }

    void readTranslation(const TomlLine &line, const std::string &value) {
        const std::string_view section = line.section;
        const bool isForAll = section == textsSection;
        if (!isForAll && !(section.starts_with(textsSection) && section[textsSection.size()] == '.')) {
            addProblem(line.number, excerpt(line.name) + " is not below [texts]");
            return;
        }
        if (value.empty()) {
            return;
        }
        TranslatedText text = {
            .section = isForAll ? "" : std::string(section.substr(textsSection.size() + 1)),
            .english = line.name,
            .shown = value,
        };
        if (const std::string problem = problemOf(text); !problem.empty()) {
            addProblem(line.number, excerpt(line.name) + " " + problem);
            return;
        }
        language_.texts.push_back(std::move(text));
    }

    /* A page may keep a text as it is while it is another one everywhere else. */
    void discardSame() {
        std::set<std::string, std::less<>> changed;
        for (const TranslatedText &text : language_.texts) {
            if (text.section.empty() && text.english != text.shown) {
                changed.insert(text.english);
            }
        }
        std::erase_if(language_.texts, [&](const TranslatedText &text) {
            return text.english == text.shown && (text.section.empty() || !changed.contains(text.english));
        });
    }

    LanguageText language_;
    std::vector<NumberedProblem> problems_;
    bool hasLetters_ = false;
};

template <typename T> void append(std::vector<uint8_t> &out, std::span<const T> values) {
    const auto *const bytes = reinterpret_cast<const uint8_t *>(values.data());
    out.insert(out.end(), bytes, bytes + values.size_bytes());
}

} // namespace

LanguageText readLanguageText(std::string_view text) {
    return LanguageReader(readToml(text)).take();
}

std::vector<uint64_t> tableOf(const LanguageText &language) {
    std::map<uint64_t, uint32_t> places;
    std::set<uint64_t> contexts;
    std::string texts;
    for (const TranslatedText &text : language.texts) {
        TextContext context;
        if (!text.section.empty()) {
            context = hashOfContext(text.section.c_str());
            contexts.insert(context.hash);
        }
        const char *const english = text.english.c_str();
        places[keyOf(english, NumbersOf(english), context)] = static_cast<uint32_t>(texts.size());
        texts += text.shown;
        texts += '\0';
    }
    if (places.empty()) {
        return {};
    }
    std::vector<uint64_t> keys;
    std::vector<uint32_t> placesInOrder;
    for (const auto &[key, place] : places) {
        keys.push_back(key);
        placesInOrder.push_back(place);
    }
    keys.insert(keys.end(), contexts.begin(), contexts.end());
    const TranslationHeader header = {
        .keyCount = static_cast<uint32_t>(places.size()),
        .contextCount = static_cast<uint32_t>(contexts.size()),
        .textSize = static_cast<uint32_t>(texts.size()),
    };
    std::vector<uint8_t> bytes;
    append(bytes, std::span(&header, 1));
    append(bytes, std::span<const uint64_t>(keys));
    append(bytes, std::span<const uint32_t>(placesInOrder));
    append(bytes, std::span<const char>(texts));
    std::vector<uint64_t> table((bytes.size() + sizeof(uint64_t) - 1) / sizeof(uint64_t));
    std::memcpy(table.data(), bytes.data(), bytes.size());
    return table;
}

} // namespace ol::loader
