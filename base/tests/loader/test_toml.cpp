#include "check.hpp"

#include "ol_loader/toml.hpp"

using namespace ol::loader;

namespace {

std::string textOf(const TomlFile &file, std::string_view section, std::string_view name) {
    const TomlLine *const line = file.find(section, name);
    const auto *const text = line ? std::get_if<std::string>(&line->value) : nullptr;
    return text ? *text : "(none)";
}

} // namespace

TEST(aNameInQuotesMayHaveAnySigns) {
    const TomlFile file = readToml("[texts]\n"
                                   "\"God mode\" = \"Modo dios\"\n"
                                   "\"a = b # c\"=\"d\" # a comment\n"
                                   "'Press \"X\"' = 'Pulsa \"X\"'\n"
                                   "\" m\" = \" m.\"\n"
                                   "plain_name = \"e\"\n");
    CHECK(file.problems.empty());
    CHECK_EQUAL(textOf(file, "texts", "God mode"), "Modo dios");
    CHECK_EQUAL(textOf(file, "texts", "a = b # c"), "d");
    CHECK_EQUAL(textOf(file, "texts", "Press \"X\""), "Pulsa \"X\"");
    CHECK_EQUAL(textOf(file, "texts", " m"), " m.");
    CHECK_EQUAL(textOf(file, "texts", "plain_name"), "e");
}

TEST(quotesInATextNeedABackslash) {
    const TomlFile file = readToml(R"("Say \"yes\"" = "Di \"sí\" \\ no")"
                                   "\n"
                                   R"(wrong = "one \n two")");
    CHECK_EQUAL(textOf(file, "", "Say \"yes\""), "Di \"sí\" \\ no");
    CHECK_EQUAL(file.problems.size(), 1U);
    CHECK_EQUAL(file.problems.at(0).line, 2);
}

TEST(linesThatSayNothingAreProblems) {
    const TomlFile file = readToml("\"open = \"x\"\n"
                                   "\"no value\"\n"
                                   "two words = \"x\"\n"
                                   "good = \"x\"\n"
                                   "\"good\" = \"y\"\n");
    CHECK_EQUAL(file.problems.size(), 4U);
    CHECK_EQUAL(file.lines.size(), 1U);
    CHECK_EQUAL(file.problems.at(3).line, 5);
    CHECK_EQUAL(textOf(file, "", "good"), "x");
}

/* Some editors put it there. */
TEST(aMarkAtTheStartOfTheFileIsSkipped) {
    const TomlFile file = readToml("\xEF\xBB\xBFname = \"x\"\r\nother = \"y\"\r\n");
    CHECK(file.problems.empty());
    CHECK_EQUAL(textOf(file, "", "name"), "x");
    CHECK_EQUAL(textOf(file, "", "other"), "y");
}
