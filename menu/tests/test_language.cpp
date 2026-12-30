#include "check.hpp"
#include "game.hpp"

#include "lang/tables.hpp"
#include "ol/ol.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

using namespace ol;

namespace {

/* Goes through the pages below the first one, and collects the texts that stay in English. */
class Missing {
  public:
    void visit(const Page &page) {
        if (!pages_.insert(&page).second) {
            return;
        }
        look(page.title);
        for (const Item &item : page.items) {
            look(item.label());
            look(item.explanation());
            if (item.kind() == ItemKind::Choice) {
                const Names names = item.choice().names;
                for (int32_t i = 0; names.contains(i); i++) {
                    look(names[i]);
                }
            } else if (item.kind() == ItemKind::Submenu) {
                visit(item.page());
            }
        }
    }

    [[nodiscard]] const std::set<std::string> &texts() const { return texts_; }
    [[nodiscard]] size_t pageCount() const { return pages_.size(); }

  private:
    void look(const char *text) {
        if (text && std::strcmp(Translated(text).text(), text) == 0) {
            texts_.insert(text);
        }
    }

    std::set<const Page *> pages_;
    std::set<std::string> texts_;
};

} // namespace

TEST(showsTheMenuInTheChosenLanguage) {
    test::start("language=0");
    test::frame();
    CHECK(std::string(Translated("Vehicle Menu").text()) == "載具");
    test::start("language=1");
    test::frame();
    CHECK(std::string(Translated("Vehicle Menu").text()) == "载具");
    test::start("language=2");
    test::frame();
    CHECK(std::string(Translated("Vehicle Menu").text()) == "Vehicle Menu");
}

/* Only names that are nothing but letters and numbers of a model stay as they are. */
TEST(showsTheNamesOfVehiclesInChinese) {
    test::start("language=0");
    test::frame();
    int32_t same = 0;
    for (const VehicleInfo &info : allVehicles()) {
        const char *const name = nameOf(info);
        same += std::strcmp(Translated(name).text(), name) == 0 ? 1 : 0;
    }
    CHECK(same == 19); /* such as BMX and FR36 */
    CHECK(std::string(Translated("'95 Cheetah").text()) == "'95 獵豹");
    CHECK(std::string(Translated("'95 Bison 900 - Style 12").text()) == "'95 野牛 900 - 樣式 12");
    CHECK(std::string(Translated("Baller ST-D - Snapmatic").text()) == "行者 ST-D - Snapmatic");
    test::start("language=2");
    test::frame();
}

/* LIST_ENGLISH=1 build/tests/menu lists what is still to be translated. Most of it are names. */
TEST(walksThroughTheMenuInChinese) {
    test::start("language=0");
    test::frame();
    Missing missing;
    missing.visit(menuDefinition.firstPage);
    CHECK(missing.pageCount() > 50);
    if (std::getenv("LIST_ENGLISH")) {
        for (const std::string &text : missing.texts()) {
            std::printf("EN|%s\n", text.c_str());
        }
    }
    test::start("language=2");
    test::frame();
}
