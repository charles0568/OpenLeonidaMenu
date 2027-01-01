#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "core/feedback.hpp"
#include "core/notice.hpp"
#include "core/question.hpp"
#include "core/view.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

bool isOn;
bool isBlocked;
const char *problem; /* or nullptr */
int32_t number;
int32_t deleted;

constexpr IntRange range = {.min = 0, .max = 3, .step = 1, .initial = 0};

constexpr Item items[] = {
    Action("Heal", [] {}),
    Action("Repair", [] { showProblem("There is no vehicle."); }),
    Action("Save", [] { showHelp("Saved."); }),
    Action("Delete", [] { ask("Delete all of them?", "They are gone for good.", [] { deleted++; }); }),
    Number("Number", number, range),
    Action("Spawn", [] { showWorking(); }),
    Toggle("Switch", isOn).disabledWhile(isBlocked, "Turn the other one off first"),
    Action("Leave", [] { deleted++; }).disabledFor([] { return problem; }),
};
constexpr Page page = {.title = "Page", .items = items};

/* An open menu whose row at the cursor answers. */
class Answers {
  public:
    explicit Answers(int32_t row) {
        test::startWithoutHud();
        isOn = false;
        isBlocked = false;
        problem = nullptr;
        number = 0;
        deleted = 0;
        press(test::openCombo);
        for (int32_t i = 0; i < row; i++) {
            press(buttons::padDown);
        }
    }

    void press(uint32_t button) {
        step(button);
        wait(1);
    }

    void step(uint32_t button) {
        const NavigationEvents events = navigation_.update(nextInput({}, button, button, {}, {}));
        answerUse(events);
        followQuestion(navigation_, true);
        updateFeedback(Navigation::usualFrame);
    }

    void wait(int32_t frames) {
        for (int32_t i = 0; i < frames; i++) {
            updateFeedback(Navigation::usualFrame);
        }
    }

    [[nodiscard]] RowAnswer answer() const { return answerOf(page, navigation_.top().cursor); }

    [[nodiscard]] const ViewRow &row() const {
        static View view;
        publishView(navigation_, config.theme, updateMovement(navigation_, config.theme, Navigation::usualFrame));
        CHECK(copyView(view));
        return view.rows[navigation_.top().cursor];
    }

  private:
    Navigation navigation_{page, 8, test::openCombo};
};

std::string notice() {
    const char *const text = currentNotice();
    return text ? text : "";
}

} // namespace

TEST(anActionLightsUpTurnsAndGetsACheckMark) {
    Answers menu(0);
    CHECK_EQUAL(menu.answer().mark, Mark::None);
    menu.step(buttons::cross);
    CHECK(menu.answer().flash > 0.5F);
    CHECK_EQUAL(menu.answer().mark, Mark::Working);
    menu.wait(10);
    CHECK_EQUAL(menu.answer().flash, 0.0F);
    CHECK_EQUAL(menu.answer().mark, Mark::Working);
    menu.wait(10);
    CHECK_EQUAL(menu.answer().mark, Mark::Done);
    CHECK_EQUAL(menu.answer().markAlpha, 1.0F);
    CHECK_EQUAL(menu.row().answer.mark, Mark::Done);
    menu.wait(25);
    CHECK_EQUAL(menu.answer().mark, Mark::Done);
    CHECK(menu.answer().markAlpha < 1.0F);
    menu.wait(30);
    CHECK_EQUAL(menu.answer().mark, Mark::None);
}

TEST(onlyTheRowThatWasUsedAnswers) {
    Answers menu(0);
    menu.step(buttons::cross);
    CHECK_EQUAL(answerOf(page, 1).flash, 0.0F);
    menu.press(buttons::padDown);
    CHECK_EQUAL(menu.answer().flash, 0.0F);
}

TEST(aProblemShakesTheRow) {
    Answers menu(1);
    menu.step(buttons::cross);
    menu.wait(1);
    CHECK(menu.answer().shift != 0.0F);
    menu.wait(30);
    CHECK_EQUAL(menu.answer().shift, 0.0F);
    CHECK_EQUAL(menu.answer().mark, Mark::None);
}

TEST(aMessageThatIsNoProblemKeepsTheCheckMark) {
    Answers menu(2);
    menu.step(buttons::cross);
    CHECK_EQUAL(notice(), "Saved.");
    menu.wait(20);
    CHECK_EQUAL(menu.answer().mark, Mark::Done);
}

TEST(whatTakesLongerHasACircle) {
    Answers menu(0);
    menu.step(buttons::cross);
    for (int32_t i = 0; i < 30; i++) {
        showWorking();
        menu.wait(1);
    }
    CHECK_EQUAL(menu.answer().mark, Mark::Working);
    menu.wait(20);
    CHECK_EQUAL(menu.answer().mark, Mark::Done);

    /* It fails after a while. */
    menu.step(buttons::cross);
    for (int32_t i = 0; i < 90; i++) {
        showWorking();
        menu.wait(1);
    }
    showProblem("It did not load.");
    menu.wait(2);
    CHECK_EQUAL(menu.answer().mark, Mark::None);
    CHECK(menu.answer().shift != 0.0F);
}

TEST(workMayStartWithThePressItself) {
    Answers menu(5);
    menu.step(buttons::cross);
    for (int32_t i = 0; i < 30; i++) {
        showWorking();
        menu.wait(1);
    }
    CHECK_EQUAL(menu.answer().mark, Mark::Working);
}

TEST(workOfBeforeIsNotForTheRow) {
    Answers menu(0);
    showWorking();
    menu.wait(1);
    showWorking();
    menu.step(buttons::cross);
    for (int32_t i = 0; i < 20; i++) {
        showWorking();
        menu.wait(1);
    }
    CHECK_EQUAL(menu.answer().mark, Mark::Done);
}

TEST(aRowWaitsForTheAnswerToItsQuestion) {
    Answers menu(3);
    menu.step(buttons::cross);
    menu.step(buttons::circle);
    CHECK_EQUAL(deleted, 0);
    CHECK_EQUAL(menu.answer().mark, Mark::None);
    menu.wait(20);
    CHECK_EQUAL(menu.answer().mark, Mark::None);

    menu.step(buttons::cross);
    menu.wait(200);
    menu.step(buttons::padUp);
    menu.step(buttons::cross);
    CHECK_EQUAL(deleted, 1);
    CHECK_EQUAL(menu.answer().mark, Mark::Working);
    menu.wait(20);
    CHECK_EQUAL(menu.answer().mark, Mark::Done);
}

TEST(aValueAtItsEndIsPushedAside) {
    Answers menu(4);
    menu.step(buttons::padLeft);
    CHECK(menu.answer().shift < 0.0F);
    menu.wait(10);
    CHECK_EQUAL(menu.answer().shift, 0.0F);
    menu.step(buttons::padRight);
    CHECK_EQUAL(menu.answer().shift, 0.0F);
}

TEST(aDisabledRowSaysWhy) {
    Answers menu(6);
    isBlocked = true;
    menu.step(buttons::cross);
    CHECK(!isOn);
    CHECK_EQUAL(notice(), "Turn the other one off first");
    menu.wait(1);
    CHECK(menu.answer().shift != 0.0F);
}

TEST(aRowIsDisabledForAsLongAsThereIsAReason) {
    Answers menu(7);
    menu.step(buttons::cross);
    CHECK_EQUAL(deleted, 1);
    problem = "Nobody is here";
    menu.step(buttons::cross);
    CHECK_EQUAL(deleted, 1);
    CHECK(menu.row().disabled);
    CHECK_EQUAL(notice(), "Nobody is here");
    problem = "The door is closed";
    menu.step(buttons::cross);
    CHECK_EQUAL(notice(), "The door is closed");
}

TEST(messagesComeAtOnceWithAndWithoutTheMenu) {
    test::start();
    test::frames(2);
    test::game.helpCalls = 0; /* the greeting */
    showHelp("First.");
    test::frame();
    CHECK(test::shows(">First.<"));
    showHelp("Second.");
    test::frame();
    CHECK(!test::shows(">First.<"));
    CHECK(test::shows(">Second.<"));
    test::openMenu();
    showHelp("Open.");
    test::frame();
    CHECK(test::shows(">Open.<"));
    CHECK_EQUAL(test::game.helpCalls, 0);

    showHelp("~b~Colours~s~"); /* only the game's own box knows these */
    CHECK_EQUAL(test::game.help, "~b~Colours~s~");
}

TEST(aMessageGoesByItself) {
    test::start();
    test::frames(2);
    showHelp("Saved.");
    test::frame();
    CHECK(test::shows(">Saved.<"));
    test::game.clock += 5'000'000;
    test::frame();
    CHECK(!test::shows(">Saved.<"));
}

TEST(aProblemLooksUnlikeOtherMessages) {
    test::start();
    test::openMenu();
    CHECK(noticeKind() == NoticeKind::None);
    showHelp("Saved.");
    CHECK(noticeKind() == NoticeKind::News);
    showProblem("Get in a car first.");
    CHECK(noticeKind() == NoticeKind::Problem);
    showHelp("Saved.");
    CHECK(noticeKind() == NoticeKind::News);
}

TEST(aMessageCatchesTheEyeAsItComes) {
    test::start();
    test::openMenu();
    showNotice("Saved.");
    CHECK_EQUAL(noticeFlash(), 1.0F);
    test::game.clock += 1'000'000;
    test::frame();
    CHECK_EQUAL(noticeFlash(), 0.0F);
}

TEST(aMessageGoesWithTheMenu) {
    test::start();
    test::openMenu();
    showNotice("Saved.");
    test::frames(2);
    CHECK_EQUAL(notice(), "Saved.");
    test::game.clock += 500'000;
    test::frame(); /* the game goes on */
    test::press(test::openCombo);
    CHECK_EQUAL(notice(), "");
}

TEST(aMessageThatWasReadGoesWithTheCursor) {
    test::start();
    test::openMenu();
    showNotice("Saved.");
    test::press(buttons::padDown);
    CHECK_EQUAL(notice(), "Saved.");
    test::game.clock += 2'000'000;
    test::frame(); /* the game goes on */
    test::press(buttons::padDown);
    CHECK_EQUAL(notice(), "");
}
