#include "check.hpp"

#include "core/language_box.hpp"
#include "core/translation.hpp"
#include "ol/text.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/language_text.hpp"

#include <string>
#include <vector>

/* The two Chinese languages that come with this edition of the menu, read and looked up as on the console. */

using namespace ol;
using namespace ol::loader;

namespace {

class Chinese {
  public:
    explicit Chinese(const char *path)
        : language_(readLanguageText(readFile(path).value_or(""))), table_(tableOf(language_)),
          texts_(Translation::in(reinterpret_cast<const uint8_t *>(table_.data()), table_.size() * sizeof(uint64_t))) {
        useTranslation(&texts_);
    }
    ~Chinese() { useTranslation(nullptr); }

    Chinese(const Chinese &) = delete;
    Chinese &operator=(const Chinese &) = delete;

    [[nodiscard]] const LanguageText &language() const { return language_; }
    [[nodiscard]] size_t size() const { return table_.size() * sizeof(uint64_t); }

  private:
    LanguageText language_;
    std::vector<uint64_t> table_;
    Translation texts_;
};

std::string shown(const RowText &text) {
    char out[128];
    return ShownWriter(out).append(text).text();
}

} // namespace

TEST(hasTraditionalChineseWithTheNamesOfVehicles) {
    const Chinese chinese("menu/languages/chinese-traditional.toml");
    CHECK(chinese.language().problems.empty());
    CHECK(chinese.language().name == "繁體中文");
    CHECK(chinese.language().letters == Letters::Chinese);
    CHECK(chinese.size() <= LanguageBox::tableSize);
    CHECK(shown("Vehicles") == "載具");
    CHECK(shown(Name{"'95 Cheetah"}) == "'95 獵豹");
    CHECK(shown(Name{"'95 Bison 900 - Style 12"}) == "'95 野牛 900 - 樣式 12");
    CHECK(shown(Name{"Baller ST-D - Snapmatic"}) == "行者 ST-D - Snapmatic");
    CHECK(shown(Name{"BMX"}) == "BMX");
}

TEST(hasSimplifiedChineseWithTheNamesOfVehicles) {
    const Chinese chinese("menu/languages/chinese.toml");
    CHECK(chinese.language().problems.empty());
    CHECK(chinese.language().name == "简体中文");
    CHECK(chinese.size() <= LanguageBox::tableSize);
    CHECK(shown("Vehicles") == "载具");
    CHECK(shown(Name{"'95 Cheetah"}) == "'95 猎豹");
}
