#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <string>

using namespace ol;

namespace {

constexpr uint64_t hashOfText(const char *text) {
    uint64_t value = 0xCBF29CE484222325;
    for (; *text != '\0'; text++) {
        value = (value ^ static_cast<uint8_t>(*text)) * 0x100000001B3;
    }
    return value;
}

struct Entry {
    uint64_t key;
    uint32_t place;
};

constexpr char letters[] = "關\0#／#\0車子";
constexpr Entry off = {hashOfText("Off"), 0};
constexpr Entry of = {hashOfText("# of #"), 4};
constexpr Entry cars = {hashOfText("Cars"), 10};

/* The keys have to be in order. */
struct Table {
    uint64_t keys[3] = {off.key, of.key, cars.key};
    uint32_t places[3] = {off.place, of.place, cars.place};

    constexpr Table() {
        for (int32_t i = 0; i < 3; i++) {
            for (int32_t j = i + 1; j < 3; j++) {
                if (keys[j] < keys[i]) {
                    const uint64_t key = keys[i];
                    const uint32_t place = places[i];
                    keys[i] = keys[j];
                    places[i] = places[j];
                    keys[j] = key;
                    places[j] = place;
                }
            }
        }
    }
};

constexpr Table table;
constexpr TranslatedPattern patterns[] = {{"Search: {}", "搜尋：{}"}, {"{} ({})", "{}（{}）"}};
constexpr Translation translation = {table.keys, table.places, letters, patterns};

/* Uses the table until the end of a test. */
struct InChinese {
    InChinese() { useTranslation(&translation); }
    ~InChinese() { useTranslation(nullptr); }
};

std::string shown(const char *text) {
    return Translated(text).text();
}

} // namespace

TEST(translatesAWholeText) {
    CHECK(shown("Off") == "Off");
    const InChinese chinese;
    CHECK(shown("Off") == "關");
    CHECK(shown("Offer") == "Offer");
    CHECK(shown("") == "");
}

TEST(keepsTheNumbersOfATranslatedText) {
    const InChinese chinese;
    CHECK(shown("3 of 128") == "3／128");
    CHECK(shown("3 of") == "3 of");
    CHECK(shown("# of 128") == "# of 128");
}

TEST(translatesTheKnownPartsOfAText) {
    const InChinese chinese;
    CHECK(shown("Search: Off") == "搜尋：關");
    CHECK(shown("Search: abc") == "搜尋：abc");
    CHECK(shown("Cars (12)") == "車子（12）");
    CHECK(shown("Cars (3 of 4)") == "車子（3／4）");
    CHECK(shown("Tow hook (small) 2") == "Tow hook (small) 2");
}
