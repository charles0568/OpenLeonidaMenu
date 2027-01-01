#pragma once

#include "game.hpp"

#include "core/language_box.hpp"
#include "core/translation.hpp"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

/* What the loader does for the languages: call it after test::start, and then give it some frames. */

namespace ol::test {

struct FakeLanguage {
    struct Entry {
        std::string english;
        std::string shown;
        std::string section; /* or empty */
    };

    std::string file;
    std::string name;
    Letters letters = Letters::European;
    std::vector<Entry> texts;
};

class FakeLanguages {
  public:
    explicit FakeLanguages(std::vector<FakeLanguage> languages) : languages_(std::move(languages)) {
        languages_.insert(languages_.begin(), {.file = "english", .name = "English"});
        for (const FakeLanguage &language : languages_) {
            LanguageName &out = box().languages[box().count++];
            copyText(out.file, language.file.c_str());
            copyText(out.name, language.name.c_str());
            out.letters = language.letters;
            out.isAsInCode = language.texts.empty() ? 1 : 0;
        }
    }

    /* Runs the menu until it has what it asked for. */
    void wait() {
        constexpr int32_t enough = 60;
        for (int32_t i = 0; i < enough; i++) {
            answer();
            frame();
        }
    }

    [[nodiscard]] int32_t answers() const { return answers_; }

    static LanguageBox &box() { return game.host.shared->languages; }

  private:
    void answer() {
        const uint32_t wanted = box().wanted;
        if (wanted == box().answer.wanted) {
            return;
        }
        const std::vector<uint8_t> table = tableOf(languages_.at((wanted & LanguageBox::placeMask) - 1));
        memcpy(box().table, table.data(), table.size());
        box().answer = {.size = static_cast<uint32_t>(table.size()), .wanted = wanted};
        answers_++;
    }

    static std::vector<uint8_t> tableOf(const FakeLanguage &language) {
        std::map<uint64_t, uint32_t> places;
        std::set<uint64_t> contexts;
        std::string texts;
        for (const FakeLanguage::Entry &entry : language.texts) {
            TextContext context;
            if (!entry.section.empty()) {
                context = hashOfContext(entry.section.c_str());
                contexts.insert(context.hash);
            }
            const char *const english = entry.english.c_str();
            places[keyOf(english, NumbersOf(english), context)] = static_cast<uint32_t>(texts.size());
            texts += entry.shown + '\0';
        }
        const TranslationHeader header = {
            .keyCount = static_cast<uint32_t>(places.size()),
            .contextCount = static_cast<uint32_t>(contexts.size()),
            .textSize = static_cast<uint32_t>(texts.size()),
        };
        std::vector<uint8_t> out;
        const auto add = [&out](const void *bytes, size_t size) {
            const auto *const first = static_cast<const uint8_t *>(bytes);
            out.insert(out.end(), first, first + size);
        };
        add(&header, sizeof header);
        for (const auto &[key, place] : places) {
            add(&key, sizeof key);
        }
        for (const uint64_t context : contexts) {
            add(&context, sizeof context);
        }
        for (const auto &[key, place] : places) {
            add(&place, sizeof place);
        }
        add(texts.data(), texts.size());
        return out;
    }

    std::vector<FakeLanguage> languages_;
    int32_t answers_ = 0;
};

} // namespace ol::test
