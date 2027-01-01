#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_languages.hpp"
#include "fake_texts.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/language.hpp"
#include "core/nav.hpp"
#include "core/notice.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace ol;
using fake::Keyboard;

namespace {

const test::FakeLanguage spanish = {
    .file = "spanish",
    .name = "Español",
    .texts =
        {
            {"Main Page", "Página principal"},
            {"Inner", "Interior"},
            {"Inner Page", "Página interior"},
            {"Flag", "Bandera"},
            {"Flag", "Pabellón", "slots"},
            {"Speed", "Velocidad"},
            {"x", " veces"},
            {"Pictures", "Imágenes"},
            {"Lamp", "Lámpara"},
            {"Open", "Abrir"},
            {"Close", "Cercano"},
            {"Close", "Cerrar", "buttons"},
            {"Search: {1}", "Buscar: {1}"},
            {"There are {1}. They are gone for good.", "Son {1}. Desaparecen para siempre."},
            {"{1} of {2} used", "de {2}, {1} en uso"},
            {"Door {1}", "Puerta {1}"},
            {"Nothing", "Nada"},
            {"Saved: {1}", "Guardado: {1}"},
        },
};

const test::FakeLanguage chinese = {
    .file = "chinese",
    .name = "简体中文",
    .letters = Letters::Chinese,
    .texts = {{"Inner", "内部"}},
};

const test::FakeLanguage traditional = {
    .file = "chinese-traditional",
    .name = "繁體中文",
    .letters = Letters::Chinese,
    .texts = {{"Inner", "內部"}},
};

const test::FakeLanguage japanese = {
    .file = "japanese",
    .name = "日本語",
    .letters = Letters::Japanese,
    .texts = {{"Inner", "内側"}},
};

/* Beside the row that leads to the languages. */
std::string note() {
    char out[LanguageName::nameSize];
    TextWriter writer(out);
    languagePage.note(writer);
    return out;
}

/* The one with the check mark on the page of the languages. */
std::string checkedRow() {
    languagePage.opened(languagePage);
    const auto isChecked = [](const Item &row) { return row.currentIcon().texture == icons::check; };
    const auto *const row = std::ranges::find_if(languagePage.items, isChecked);
    return row != languagePage.items.end() ? row->label() : "";
}

std::string shown(const RowText &text) {
    char out[128];
    return ShownWriter(out).append(text).text();
}

/* The menu in Spanish, on its first page. */
struct SpanishMenu {
    SpanishMenu() {
        test::start("language=spanish\n");
        languages = std::make_unique<test::FakeLanguages>(std::vector{spanish, chinese});
        languages->wait();
        test::openMenu();
    }

    std::unique_ptr<test::FakeLanguages> languages;
};

/* The game's file of texts, with the two that tell its language. */
class GameNames {
  public:
    explicit GameNames(const char *crowbar, const char *basketball = "Basketball") {
        put(3, Weapon::Crowbar, texts_.plain);
        ball_ = {.kind = &texts_.plainKind, .textOrCount = basketball, .forms = nullptr};
        put(4, Weapon::Basketball, ball_);
        load(crowbar);
    }

    void load(const char *crowbar) {
        texts_.plain.textOrCount = crowbar;
        texts_.list.entries = static_cast<const void *>(texts_.entries);
    }

    /* A look at them crashes the tests from now on, as it does the game. */
    void unload() { texts_.list.entries = reinterpret_cast<const void *>(0x10000); }

  private:
    void put(int32_t slot, Weapon weapon, const test::FakeTexts::Text &text) {
        const uint32_t key = infoOf(weapon)->textKey;
        texts_.groups[test::FakeTexts::groupOf(key)].put(slot, key, text);
    }

    test::FakeTexts texts_;
    test::FakeTexts::Text ball_;
};

} // namespace

TEST(theMenuIsInTheChosenLanguage) {
    const SpanishMenu menu;
    CHECK(test::shows(">Página principal<"));
    CHECK(test::shows(">Interior<"));
    CHECK(test::shows(">Scale<")); /* not translated */
    CHECK(test::shows("Cerrar"));
    CHECK(test::choose("Interior"));
    CHECK(test::shows(">Página interior<"));
    CHECK(test::shows(">Bandera<"));
    CHECK(test::shows("veces"));
}

TEST(englishAsksForNothing) {
    test::start();
    test::FakeLanguages languages({spanish});
    languages.wait();
    CHECK_EQUAL(languages.answers(), 0);
    CHECK(currentTranslation() == nullptr);
    CHECK_EQUAL(test::FakeLanguages::box().wanted, 0U);
}

TEST(untilThePlayerChoosesTheMenuIsInTheLanguageOfTheGame) {
    struct Game {
        const char *crowbar;
        const char *basketball;
        const char *expected;
    };
    for (const Game &game : {Game{"撬棍", "篮球", "简体中文"},
                             {"撬棍", "籃球", "繁體中文"},
                             {"バール", "バスケットボール", "日本語"},
                             {"쇠지렛대", "농구공", "English"}, /* no file */
                             {"Palanca", "Balón de baloncesto", "English"}}) {
        test::start();
        const GameNames names(game.crowbar, game.basketball);
        test::FakeLanguages languages({chinese, traditional, japanese, spanish});
        languages.wait();
        CHECK_EQUAL(note(), game.expected);
        CHECK_EQUAL(checkedRow(), game.expected);
        CHECK_EQUAL(chosenLanguage, "");
    }
}

TEST(aGameInOneKindOfChineseDoesNotTakeTheOther) {
    test::start();
    const GameNames names("撬棍", "籃球");
    test::FakeLanguages languages({chinese});
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "Inner");
    CHECK_EQUAL(checkedRow(), "English");
    CHECK_EQUAL(languages.answers(), 0);
}

TEST(theChoiceOfThePlayerCountsMoreThanTheGame) {
    test::start("language=english\n");
    const GameNames names("撬棍", "篮球");
    test::FakeLanguages languages({chinese});
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "Inner");
    CHECK_EQUAL(checkedRow(), "English");
}

TEST(theLanguageOfTheGameStaysWhileItLoads) {
    test::start();
    GameNames names("撬棍", "篮球");
    test::FakeLanguages languages({chinese});
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "内部");
    test::game.loading = 1;
    names.unload();
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "内部");
    names.load("Palanca");
    test::game.loading = 0;
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "Inner");
}

TEST(anotherLanguageAppliesAtOnceAndIsSaved) {
    test::start();
    test::FakeLanguages languages({spanish});
    languages.wait();
    languagePage.opened(languagePage);
    CHECK_EQUAL(languagePage.items.size(), 2);
    const Item &row = languagePage.items[1];
    CHECK_EQUAL(row.label(), "Español");
    CHECK(row.currentIcon().texture != icons::check);
    row.action()(row);
    languages.wait();
    CHECK_EQUAL(row.currentIcon().texture, icons::check);
    CHECK_EQUAL(shown("Inner"), "Interior");
    CHECK_EQUAL(chosenLanguage, "spanish");
    CHECK_EQUAL(note(), "Español");

    const Item &back = languagePage.items[0];
    back.action()(back);
    CHECK_EQUAL(shown("Inner"), "Inner");
}

TEST(aLanguageThatIsGoneShowsEnglish) {
    test::start("language=klingon\n");
    test::FakeLanguages languages({spanish});
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "Inner");
    CHECK_EQUAL(chosenLanguage, "klingon"); /* the file may come back */
}

TEST(aLanguageNeedsItsLettersInTheGame) {
    test::start("language=chinese\n");
    test::FakeLanguages languages({chinese});
    languages.wait();
    languagePage.opened(languagePage);
    const Item &row = languagePage.items[1];
    CHECK(row.isDisabled());
    CHECK_EQUAL(row.label(), "Chinese"); /* the game would show boxes for its own name */
    CHECK_EQUAL(note(), "Chinese");
    CHECK_EQUAL(row.disabledReason(), "The game only has these letters while it runs in Chinese");
    CHECK_EQUAL(shown("Inner"), "Inner");
}

TEST(theTextsOfTheGameAreLeftAloneWhileItLoads) {
    test::start("language=chinese\n");
    GameNames names("撬棍");
    test::FakeLanguages languages({chinese});
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "内部");

    test::game.loading = 1;
    names.unload();
    languages.wait();
    languagePage.opened(languagePage);
    CHECK(!languagePage.items[1].isDisabled()); /* as far as is known */
    CHECK(hasLettersFor("内部"));
    CHECK_EQUAL(shown("Inner"), "内部");

    names.load("Pied-de-biche");
    test::game.loading = 0;
    languages.wait();
    languagePage.opened(languagePage);
    CHECK(languagePage.items[1].isDisabled());
    CHECK(!hasLettersFor("内部"));
    CHECK_EQUAL(shown("Inner"), "Inner");
}

TEST(theTextsOfTheGameAreReadOncePerLoadingScreen) {
    test::start("language=chinese\n");
    GameNames names("撬棍");
    test::FakeLanguages languages({chinese});
    languages.wait();
    names.unload(); /* the game may do that before it tells that it loads */
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "内部");
}

TEST(beforeTheFirstPlayTheGameCountsAsEuropean) {
    test::start("language=chinese\n");
    test::game.loading = 1;
    test::frame();
    resetLanguage();
    GameNames names("撬棍");
    names.unload();
    test::FakeLanguages languages({chinese});
    languages.wait();
    CHECK(!hasLettersFor("内部"));
    CHECK_EQUAL(shown("Inner"), "Inner");

    names.load("撬棍");
    test::game.loading = 0;
    languages.wait();
    CHECK_EQUAL(shown("Inner"), "内部");
}

TEST(namesStayAsTheyAre) {
    const SpanishMenu menu;
    CHECK_EQUAL(shown("Lamp"), "Lámpara");
    CHECK_EQUAL(shown(Name{"Lamp"}), "Lamp");
    CHECK_EQUAL(shown(Action(Name{"Lamp"}, nullptr).labelText()), "Lamp");
    constexpr const char *names[] = {"Lamp", nullptr};
    CHECK_EQUAL(shown(textAt(names, 0)), "Lámpara");
    CHECK_EQUAL(shown(textAt(Names::asTheyAre(names), 0)), "Lamp");
}

TEST(partsMayStandInAnotherOrder) {
    const SpanishMenu menu;
    char text[64];
    CHECK_EQUAL(ShownWriter(text).write("{1} of {2} used", 3, 8).text(), "de 8, 3 en uso");
    CHECK_EQUAL(TextWriter(text).write("{1} of {2} used", 3, 8).text(), "3 of 8 used");
    CHECK_EQUAL(ShownWriter(text).write("Not there: {1}", MenuText{"Lamp"}).text(), "Not there: Lámpara");
    CHECK_EQUAL(ShownWriter(text).write("Not there: {1}", "Lamp").text(), "Not there: Lamp");
}

TEST(numbersInATextCanBeAnything) {
    const SpanishMenu menu;
    CHECK_EQUAL(shown("Door 3"), "Puerta 3");
    CHECK_EQUAL(shown("Door 12"), "Puerta 12");
    CHECK_EQUAL(shown("Lamp (12 m)"), "Lámpara (12 m)"); /* what stands behind it */
    CHECK_EQUAL(shown("Lamp R2"), "Lamp R2");
}

TEST(aWordCanMeanSomethingElseOnAPage) {
    const SpanishMenu menu;
    char text[32];
    const auto on = [&](const char *title) {
        return std::string(ShownWriter(text, contextOf(title)).append(RowText("Flag")).text());
    };
    CHECK_EQUAL(on("Inner Page"), "Bandera");
    CHECK_EQUAL(on("Slots"), "Pabellón");
    CHECK_EQUAL(shownText("Close"), "Cercano");
    CHECK_EQUAL(shownText("Close", "buttons"), "Cerrar");
}

TEST(aLabelThatIsPutTogetherStaysInBothLanguages) {
    const SpanishMenu menu;
    LabelRoom<32> room;
    const RowText label = room.write("Saved: {1}", MenuText{"Lamp"});
    CHECK_EQUAL(label.text(), "Saved: Lamp");
    CHECK_EQUAL(shown(label), "Guardado: Lámpara");
    LabelRoom<32> other;
    const RowText copy = other.copy(label);
    room.write("Nothing");
    CHECK_EQUAL(copy.text(), "Saved: Lamp");
    CHECK_EQUAL(shown(copy), "Guardado: Lámpara");
}

TEST(messagesAreInTheLanguageAndForOthersInEnglish) {
    const SpanishMenu menu;
    showHelp({"Saved: {1}", "Lamp"});
    test::frame();
    CHECK_EQUAL(currentNotice(), "Saved: Lamp");
    CHECK(test::shows("Guardado: Lamp"));
}

TEST(questionsAreInTheLanguage) {
    const SpanishMenu menu;
    test::files = 3;
    CHECK(test::choose("Files"));
    CHECK(test::choose("Delete the files"));
    test::frame();
    CHECK(test::shows("Son 3. Desaparecen para siempre."));
}

/* Names have a section of their own, so that what the player typed is never taken for a text of the menu. */
TEST(namesAreOnlyFoundInTheirSection) {
    test::start();
    test::FakeLanguages languages({{.file = "spanish",
                                    .name = "Español",
                                    .texts = {{"Lamp", "Lámpara"},
                                              {"Cheetah", "Guepardo", "names"},
                                              {"'{1} Cheetah", "Guepardo del '{1}", "names"},
                                              {"Style {1}", "Estilo {1}", "names"},
                                              {"The {1} is yours now.", "Ahora es tuyo: {1}."}}}});
    copyText(chosenLanguage, "spanish");
    languages.wait();
    CHECK(hasOwnNames());
    CHECK_EQUAL(shown(Name{"Cheetah"}), "Guepardo");
    CHECK_EQUAL(shown(Name{"'95 Cheetah"}), "Guepardo del '95");
    CHECK_EQUAL(shown(Name{"Cheetah - Style 12"}), "Guepardo - Estilo 12");
    CHECK_EQUAL(shown(Name{"Cheetah - Cops"}), "Guepardo - Cops");
    CHECK_EQUAL(shown(Name{"Lamp"}), "Lamp");
    CHECK_EQUAL(shown("Cheetah"), "Cheetah");
    const Message message = {"The {1} is yours now.", Name{"Cheetah"}};
    CHECK_EQUAL(message.shown(), "Ahora es tuyo: Guepardo.");
    CHECK_EQUAL(message.english(), "The Cheetah is yours now.");
}

TEST(searchesInBothLanguages) {
    const SpanishMenu menu;
    Keyboard::use();
    test::press(buttons::r3);
    Keyboard::confirm("bandera");
    CHECK(test::shows(">Buscar: bandera<"));
    CHECK(test::shows(">Bandera<"));
    test::press(buttons::r3);
    Keyboard::confirm("flag");
    CHECK(test::shows(">Bandera<"));
}

TEST(lettersAreNeverCutInHalf) {
    const SpanishMenu menu;
    char text[4];
    CHECK_EQUAL(TextWriter(text).append("内部").text(), "内");
    CHECK_EQUAL(TextWriter(text).append("ab内c").text(), "ab"); /* and nothing behind it */
    char small[8];
    CHECK_EQUAL(ShownWriter(small).append(MenuText{"Pictures"}).text(), "Imágen");
}

TEST(aLineEndsBetweenWideLetters) {
    CHECK(canBreakAt("内部", 3));
    CHECK(!canBreakAt("内。", 3)); /* no line starts with a full stop */
    CHECK(!canBreakAt("（内", 3));
    CHECK(canBreakAt("one two", 3));
    CHECK(!canBreakAt("one two", 2));
}
