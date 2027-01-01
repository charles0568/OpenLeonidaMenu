#include "check.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/panel.hpp"
#include "core/view.hpp"
#include "ol/ol.hpp"

#include <cmath>
#include <string>

using namespace ol;

namespace {

constexpr uint64_t pause = 5'000'000; /* microseconds without a frame */

/* A game with files to delete: from the menu, with a hotkey and on the quick wheel. */
class FilesGame {
  public:
    explicit FilesGame(const std::string &settings = "") {
        test::useShortcuts(true);
        test::files = 5;
        test::whyNotDelete = nullptr;
        test::start((settings + "quick_wheel_rows=files/delete_the_files\nhotkey_r1_l2=files/delete_the_files\n" +
                     "hotkey_r1_up=inner/flag\n")
                        .c_str());
        speed = 1.0F;
        health = 100;
        test::put(addresses::scriptTimeScale, &speed);
        test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].i = health; });
        test::frame();
    }

    FilesGame(const FilesGame &) = delete;
    FilesGame &operator=(const FilesGame &) = delete;

    ~FilesGame() {
        test::whyNotDelete = nullptr;
        test::onFrame = nullptr;
        test::frame();
        test::useShortcuts(false);
    }

    static void askInMenu() {
        test::openMenu();
        if (!test::shows(">Main Page<")) { /* the categories start with the first one */
            while (!test::shows(">Number of files<")) {
                test::press(buttons::r1);
            }
        } else {
            CHECK(test::choose("Files"));
        }
        CHECK(test::choose("Delete the files"));
    }

    static void askWithHotkey() {
        constexpr uint32_t hold = buttons::r3 | buttons::r1;
        test::frame(hold);
        test::frame(hold | buttons::l2);
        test::frame();
    }

    static void askOnWheel() {
        test::frame(buttons::r3);
        test::frame(buttons::r3 | buttons::padLeft);
        test::frame(buttons::padLeft, {.x = 0, .y = -128});
        test::frame();
        test::frame();
    }

    static inline float speed; /* what the game reads */
    static inline int32_t health;
};

bool isAsked() {
    return test::shows(">Delete the files?<") && FilesGame::speed == World::slowest;
}

bool isGone() {
    return !test::shows(">Delete the files?<") && FilesGame::speed == 1.0F;
}

const View &shownView() {
    static View view;
    CHECK(copyView(view));
    return view;
}

std::string selectedLabel() {
    const Item *const item = selectedItem();
    return item ? item->label() : "";
}

/* From each place, the question is there, `end` closes it, and nothing is deleted. */
void endsWithoutAnswer(void (*end)()) {
    for (void (*askFrom)() : {FilesGame::askInMenu, FilesGame::askWithHotkey, FilesGame::askOnWheel}) {
        const FilesGame game;
        askFrom();
        CHECK(isAsked());
        test::press(buttons::padUp); /* Yes is selected */
        end();
        CHECK_EQUAL(FilesGame::speed, 1.0F);
        test::game.loading = 0;
        test::game.isHudVisible = true;
        FilesGame::health = 100;
        test::frames(60);
        CHECK_EQUAL(FilesGame::speed, 1.0F);
        CHECK(selectedLabel() != "Yes");
        test::press(buttons::cross); /* whatever this uses, it is not the answer */
        CHECK(test::files == 5);
        test::press(buttons::circle);
        if (!isMenuOpen()) {
            test::openMenu();
        }
        CHECK(selectedLabel() != "Yes" && selectedLabel() != "No");
    }
}

} // namespace

TEST(yesDoesItAndNoDoesNot) {
    const FilesGame game;
    FilesGame::askInMenu();
    CHECK(isAsked());
    CHECK(test::shows("There are 5."));
    CHECK_EQUAL(selectedLabel(), "No");
    test::press(buttons::cross); /* a second press by mistake is no answer */
    test::frame();
    CHECK(isGone());
    CHECK_EQUAL(test::files, 5);
    CHECK_EQUAL(selectedLabel(), "Delete the files");

    test::press(buttons::cross);
    test::press(buttons::circle);
    test::frame();
    CHECK(isGone());
    CHECK_EQUAL(test::files, 5);
    CHECK_EQUAL(selectedLabel(), "Delete the files");

    test::press(buttons::cross);
    CHECK(test::choose("Yes"));
    test::frame();
    CHECK(isGone());
    CHECK_EQUAL(test::files, 0);
    CHECK_EQUAL(selectedLabel(), "Delete the files");
}

TEST(aRowOnlyAsksWhenItHasTo) {
    const FilesGame game;
    test::files = 0;
    FilesGame::askInMenu();
    CHECK(!test::shows(">Delete the files?<"));
    CHECK_EQUAL(FilesGame::speed, 1.0F);
    CHECK_EQUAL(test::game.message, "There are no files.");
}

TEST(aHotkeyAndTheWheelAskWithTheMenuClosed) {
    for (void (*askFrom)() : {FilesGame::askWithHotkey, FilesGame::askOnWheel}) {
        const FilesGame game;
        askFrom();
        CHECK(isAsked());
        CHECK_EQUAL(selectedLabel(), "No");
        const uint32_t hidden = test::frame(buttons::circle);
        CHECK((hidden & buttons::circle) != 0);
        test::frame();
        CHECK(!isMenuOpen());
        CHECK_EQUAL(FilesGame::speed, 1.0F);
        CHECK_EQUAL(test::files, 5);

        askFrom();
        CHECK(test::choose("Yes"));
        CHECK_EQUAL(test::files, 0);
        CHECK(!isMenuOpen());
        CHECK_EQUAL(FilesGame::speed, 1.0F);
    }
}

TEST(nothingBehindTheQuestionCanBeUsed) {
    const FilesGame game;
    test::flag = false;
    FilesGame::askInMenu();
    for (const uint32_t button : {buttons::triangle, buttons::r3, buttons::square, buttons::l1, buttons::r1}) {
        test::press(button);
        CHECK(isAsked());
        CHECK_EQUAL(selectedLabel(), "No");
    }
    test::frame(buttons::r3 | buttons::r1);
    test::frame(buttons::r3 | buttons::r1 | buttons::padUp);
    test::frames(2);
    CHECK(!test::flag);
    test::press(buttons::padDown);
    test::press(buttons::circle);
    test::frame();
    CHECK(!test::flag);
    CHECK(isGone());
}

TEST(theGameEndsAQuestion) {
    endsWithoutAnswer([] {
        FilesGame::health = 0;
        test::frame(buttons::cross);
    });
    endsWithoutAnswer([] {
        test::game.loading = 1;
        test::frame(buttons::cross);
    });
    endsWithoutAnswer([] {
        static int32_t other;
        test::game.player = &other;
        test::frame(buttons::cross);
    });
    endsWithoutAnswer([] { /* the pause menu */
                           test::game.clock += pause;
                           ol_core_pad(0, 0, 0, 0, 0, 0);
                           CHECK_EQUAL(FilesGame::speed, 1.0F);
                           test::frame(buttons::cross);
    });
    endsWithoutAnswer([] { /* a scene */
                           test::game.isHudVisible = false;
                           test::frames(40);
    });
}

TEST(closingTheMenuEndsAQuestion) {
    endsWithoutAnswer([] { test::press(test::openCombo); });
}

TEST(anotherBuildEndsAQuestion) {
    const FilesGame game;
    FilesGame::askWithHotkey();
    CHECK(isAsked());
    test::press(buttons::padUp);
    test::game.host.shared->leave.isAsked = 1;
    test::frame(buttons::cross);
    CHECK_EQUAL(FilesGame::speed, 1.0F);
    test::frames(5);
    CHECK_EQUAL(test::files, 5);
}

TEST(aRowThatIsDisabledMeanwhileDoesNothing) {
    const FilesGame game;
    FilesGame::askInMenu();
    test::press(buttons::padUp);
    test::whyNotDelete = "The disk is full";
    test::frame(buttons::cross);
    test::frame();
    CHECK_EQUAL(test::files, 5);
    CHECK_EQUAL(test::game.message, "The disk is full");
    CHECK(isGone());
}

TEST(aQuestionCanLeadToAnother) {
    const FilesGame game;
    static int32_t done;
    static bool isWanted;
    done = 0;
    isWanted = true;
    test::onFrame = [] {
        if (isWanted) {
            isWanted = false;
            const int32_t number = test::files + 2;
            ask("First?", "One.", [number] { ask("Second?", "Two.", [number] { done = number; }); });
        }
    };
    test::frame();
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(done, 0);
    CHECK_EQUAL(FilesGame::speed, World::slowest);
    CHECK_EQUAL(selectedLabel(), "No");
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(done, 7);
    CHECK(!isMenuOpen());
}

TEST(pagesBehindAQuestionFromAHotkeyAreNotOpen) {
    const FilesGame game;
    static const Page *files;
    test::openMenu();
    CHECK(test::select("Files"));
    files = &selectedItem()->page();
    test::press(buttons::cross);
    CHECK(isPageOpen(*files));
    test::press(test::openCombo);
    FilesGame::askWithHotkey();
    CHECK(isAsked());
    CHECK(!isPageOpen(*files));
    test::press(buttons::circle);
    FilesGame::askInMenu();
    CHECK(isPageOpen(*files));
}

TEST(aQuestionIsInTheMiddleWithItsText) {
    for (const char *settings : {"", "menu_style=1\n", "anchor=2\noffset_y=1200\nshow_explanations=0\n"}) {
        const FilesGame game(settings);
        FilesGame::askInMenu();
        showHelp("Something else.");
        test::frame();
        const View &view = shownView();
        const Box frame = Panel(view.theme, view.rowCount).frame;
        CHECK(view.isWindow);
        CHECK_EQUAL(view.rowCount, 2);
        CHECK_EQUAL(view.categoryCount, 0);
        CHECK(std::abs((frame.x + frame.right()) - stageWidth) <= 2.0F);
        CHECK(std::abs((frame.y + frame.bottom()) - stageHeight) <= 2.0F);
        CHECK_EQUAL(std::string(view.explanation), "There are 5. They are gone for good.");
        CHECK(view.message == NoticeKind::None);
        CHECK_EQUAL(std::string(view.position), "");
    }
}
