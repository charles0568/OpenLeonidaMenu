#include "check.hpp"
#include "wave_file.hpp"

#include "core/explanation.hpp"
#include "core/translation.hpp"
#include "ol_loader/language_text.hpp"
#include "ol_loader/languages.hpp"

#include <memory>
#include <string>

using namespace ol;
using namespace ol::loader;

namespace {

constexpr const char *spanish = R"(name = "Español"

[texts]
"God mode" = "Modo dios"
"Door {1}" = "Puerta {1}"
"Speed" = "Speed"
"Empty" = ""
"Back" = "Atrás"

[texts.tattoos]
"Back" = "Espalda"
"God mode" = "God mode"
"Speed" = "Speed"
)";

/* As the core reads it. */
class Table {
  public:
    explicit Table(std::vector<uint64_t> words)
        : words_(std::move(words)),
          texts_(Translation::in(reinterpret_cast<const uint8_t *>(words_.data()), words_.size() * sizeof(uint64_t))) {}

    [[nodiscard]] std::string find(const char *english, const char *section = nullptr) const {
        const TextContext context = section ? hashOfContext(section) : TextContext();
        const char *const shown = texts_.find(keyOf(english, NumbersOf(english), context));
        return shown ? shown : "(none)";
    }

    [[nodiscard]] const Translation &texts() const { return texts_; }

  private:
    std::vector<uint64_t> words_;
    Translation texts_;
};

std::string problemOf(const std::string &line) {
    const LanguageText language = readLanguageText("[texts]\n" + line + "\n");
    return language.problems.empty() ? "" : language.problems.front();
}

bool has(const std::string &text, const std::string &part) {
    return text.find(part) != std::string::npos;
}

/* The folder on the console, and what the core does with it. */
struct Player {
    SongFolder folder;
    std::unique_ptr<LanguageBox> box = std::make_unique<LanguageBox>();
    std::vector<uint64_t> frenchTable = tableOf(readLanguageText("[texts]\n\"Yes\" = \"Oui\""));
    std::vector<BuiltInLanguage> builtIn = {
        {.about = {.file = "english", .name = "English", .isAsInCode = 1}, .table = {}},
        {.about = {.file = "french", .name = "Français"}, .table = frenchTable},
    };
    LanguageTexts texts{Process(1), reinterpret_cast<uint64_t>(box.get()), folder.path(), builtIn};

    void readAll() const { readLanguages(folder.path(), builtIn, *box); }

    std::string ask(uint32_t place, const char *english) {
        const uint32_t number = (box->wanted >> LanguageBox::placeBits) + 1;
        box->wanted = (number << LanguageBox::placeBits) | (place + 1);
        texts.poll();
        CHECK_EQUAL(box->answer.wanted, box->wanted);
        const Translation there = Translation::in(box->table, box->answer.size);
        const char *const shown = there.find(keyOf(english, NumbersOf(english)));
        return shown ? shown : "(none)";
    }
};

} // namespace

TEST(aLanguageFileSaysItsNameAndTexts) {
    const LanguageText language = readLanguageText(spanish);
    CHECK(language.problems.empty());
    CHECK_EQUAL(language.name, "Español");
    CHECK(language.letters == Letters::European);

    const Table table(tableOf(language));
    CHECK_EQUAL(table.find("God mode"), "Modo dios");
    CHECK_EQUAL(table.find("Door 12"), "Puerta {1}");
    CHECK_EQUAL(table.find("Empty"), "(none)");
    CHECK_EQUAL(table.find("Back"), "Atrás");
    CHECK_EQUAL(table.find("Back", "tattoos"), "Espalda");
    CHECK(table.texts().hasContext(hashOfContext("tattoos")));
    CHECK(!table.texts().hasContext(hashOfContext("other")));
}

TEST(aTextThatIsAsInTheCodeCostsNothing) {
    const LanguageText language = readLanguageText(spanish);
    const Table table(tableOf(language));
    CHECK_EQUAL(table.find("Speed"), "(none)");
    CHECK_EQUAL(table.find("Speed", "tattoos"), "(none)");
    CHECK_EQUAL(table.find("God mode", "tattoos"), "God mode"); /* as it is another one elsewhere */
    CHECK(tableOf(readLanguageText("name = \"English\"\n[texts]\n\"Speed\" = \"Speed\"")).empty());
}

TEST(theNameTellsTheLettersWhenTheFileDoesNot) {
    CHECK(readLanguageText("name = \"简体中文\"\nletters = \"chinese\"").letters == Letters::Chinese);
    CHECK(readLanguageText("name = \"日本語 (にほんご)\"").letters == Letters::Japanese);
    CHECK(readLanguageText("name = \"한국어\"").letters == Letters::Korean);
    CHECK_EQUAL(readLanguageText("name = \"x\"\nletters = \"runes\"").problems.size(), 1U);
}

TEST(aWrongLineIsNamedAndShowsEnglish) {
    CHECK(has(problemOf("\"Door 3\" = \"Puerta 3\""), "line 2: "));
    CHECK(has(problemOf("\"Door 3\" = \"Puerta 3\""), "{1}"));
    CHECK(has(problemOf("\"Door {1}\" = \"Puerta {2}\""), "does not have"));
    CHECK(has(problemOf("\"~b~Hello~s~\" = \"~b~Hola\""), "~"));
    CHECK(has(problemOf("\"Hello\" = \"\xFFola\""), "UTF-8"));
    CHECK(has(problemOf("\"Hello\" = 3"), "text in quotes"));
    CHECK(has(problemOf("\"Hello\" = \"" + std::string(explanationCapacity, 'a') + "\""), "too long"));
    CHECK(has(problemOf("\"Hello\" = \"a\"\n\"Hello\" = \"b\""), "line 3: "));
    CHECK(problemOf("\"R2: Door {1}\" = \"R2: {1}\"").empty());

    const LanguageText language = readLanguageText("author = \"x\"\n[text]\n\"a b\" = \"c\"\n[texts]\n\"d\" = \"e\"");
    CHECK_EQUAL(language.problems.size(), 2U);
    CHECK_EQUAL(language.texts.size(), 1U);
}

TEST(listsTheLanguagesWithEnglishFirst) {
    const Player player;
    player.folder.write("spanish.toml", spanish);
    player.folder.write("Danish.TOML", "");
    player.folder.write("notes.txt", "");
    player.readAll();
    CHECK_EQUAL(player.box->count, 4);
    CHECK_EQUAL(player.box->languages[0].file, "english");
    CHECK_EQUAL(player.box->languages[0].isAsInCode, 1U);
    CHECK_EQUAL(player.box->languages[1].name, "Danish");
    CHECK_EQUAL(player.box->languages[2].name, "Français");
    CHECK_EQUAL(player.box->languages[3].name, "Español");
}

TEST(englishIsThereWithoutAnyFile) {
    const Player player;
    readLanguages(player.folder.path("languages"), {}, *player.box);
    CHECK_EQUAL(player.box->count, 1);
    CHECK_EQUAL(player.box->languages[0].name, "English");
}

TEST(aFileOfThePlayerReplacesABuiltInOne) {
    Player player;
    player.readAll();
    CHECK_EQUAL(player.ask(1, "Yes"), "Oui");

    player.folder.write("French.toml", "name = \"Le mien\"\n[texts]\n\"Yes\" = \"Ouais\"");
    player.readAll();
    CHECK_EQUAL(player.box->count, 2);
    CHECK_EQUAL(player.box->languages[1].name, "Le mien");
    CHECK_EQUAL(player.ask(1, "Yes"), "Ouais");
}

TEST(aChangedFileIsReadAgain) {
    Player player;
    player.folder.write("english.toml", "[texts]\n\"Yes\" = \"Yep\"");
    player.readAll();
    CHECK_EQUAL(player.box->languages[0].isAsInCode, 0U);
    CHECK_EQUAL(player.ask(0, "Yes"), "Yep");
    player.folder.write("english.toml", "[texts]\n\"Yes\" = \"Aye\"\nbroken");
    CHECK_EQUAL(player.ask(0, "Yes"), "Aye");
    std::filesystem::remove(player.folder.path("english.toml"));
    CHECK_EQUAL(player.ask(0, "Yes"), "(none)");
}
