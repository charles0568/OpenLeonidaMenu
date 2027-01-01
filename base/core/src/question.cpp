#include "core/question.hpp"

#include "core/explanation.hpp"
#include "core/feedback.hpp"
#include "core/play.hpp"
#include "core/used_last.hpp"
#include "ol/native.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

enum class Step : uint8_t { None, Asked, Shown };
enum class Answer : uint8_t { None, Yes, No };

Step step;
Answer answer;
char title[96];
char text[explanationCapacity];
char titleOnScreen[sizeof title * 2]; /* both in the language of the player */
char textOnScreen[explanationCapacity];
detail::KeptFunction agreed;

const Item *rowInUse; /* or nullptr */
Item asker;           /* a copy, as its page may get other rows */
bool wasUsable;
RowPath askerPath; /* or empty when it does not count as used */

bool wasAlive;
uintptr_t character;

enum class Program : uint8_t { None, Asks, SaysYes };

Program program;
char toldProgram[sizeof title + sizeof text];

constexpr Item answers[] = {
    Action("Yes", [] { answer = Answer::Yes; }).about(text),
    Action("No", [] { answer = Answer::No; }).about(text),
};
constexpr int32_t rowOfNo = 1;

uintptr_t currentCharacter() {
    return addresses::playerPed.variable<uintptr_t>();
}

bool isAskerDisabled() {
    return wasUsable && !asker.isUsable();
}

/* The player may have forgotten it by then, or it was about somebody else. */
bool isInterrupted() {
    return wasGamePaused() || (wasAlive && !isPlayerAlive()) || currentCharacter() != character;
}

void show(Navigation &navigation) {
    step = Step::Shown;
    wasAlive = isPlayerAlive();
    character = currentCharacter();
    navigation.showWindow(questionPage, rowOfNo);
}

/* What it does may ask the next question. */
void agree() {
    const detail::KeptFunction work = agreed;
    const RowPath path = askerPath;
    const Item row = asker;
    {
        const RowInUse inUse(row);
        work();
    }
    noteUse(path);
    if (step == Step::None) {
        answerForUsedRow(true);
    }
}

/* Returns whether that closed the menu. */
bool finish(Navigation &navigation, bool isAgreed) {
    step = Step::None;
    const bool isClosed = navigation.endWindow(questionPage);
    if (isAgreed) {
        agree();
    } else {
        answerForUsedRow(false);
    }
    return isClosed;
}

void writeTitle(TextWriter &out) {
    out.append(titleOnScreen);
}

} // namespace

const Page questionPage = {.title = title, .items = answers, .isWindow = true, .writeTitle = writeTitle};

const char *shownQuestionText() {
    return textOnScreen;
}

void detail::ask(const Message &newTitle, const Message &newText, const KeptFunction &yes) {
    if (program == Program::SaysYes) {
        yes();
        return;
    }
    if (program == Program::Asks) {
        TextWriter(toldProgram).append(newTitle.english(), " ", newText.english());
        return;
    }
    if (step != Step::None) {
        return;
    }
    TextWriter(title).append(newTitle.english());
    TextWriter(text).append(newText.english());
    TextWriter(titleOnScreen).append(newTitle.shown());
    TextWriter(textOnScreen).append(newText.shown());
    agreed = yes;
    asker = rowInUse ? *rowInUse : Item();
    wasUsable = rowInUse && rowInUse->isUsable();
    askerPath = {};
    answer = Answer::None;
    step = Step::Asked;
}

void resetQuestion() {
    step = Step::None;
    rowInUse = nullptr;
    program = Program::None;
}

bool isQuestionAsked() {
    return step == Step::Asked;
}

void noteUseAfterYes(const RowPath &path) {
    askerPath = path;
}

bool followQuestion(Navigation &navigation, bool canShow) {
    bool isClosed = false;
    if (step == Step::Shown) {
        const bool isOnScreen = canShow && navigation.isOpen() && navigation.top().page == &questionPage;
        const bool isOver = !isOnScreen || isInterrupted();
        const bool isRefused = !isOver && isAskerDisabled();
        if (!isOver && !isRefused && answer == Answer::None) {
            return false;
        }
        isClosed = finish(navigation, !isOver && !isRefused && answer == Answer::Yes);
        if (isRefused) {
            explainRefusal(asker);
        }
    }
    if (step != Step::Asked) {
        return isClosed;
    }
    if (canShow) {
        show(navigation);
        return false;
    }
    step = Step::None;
    answerForUsedRow(false);
    return isClosed;
}

RowInUse::RowInUse(const Item &row) : before_(rowInUse) {
    rowInUse = &row;
}

RowInUse::~RowInUse() {
    rowInUse = before_;
}

ProgramInUse::ProgramInUse(bool saysYes) {
    toldProgram[0] = '\0';
    program = saysYes ? Program::SaysYes : Program::Asks;
}

ProgramInUse::~ProgramInUse() {
    program = Program::None;
}

const char *ProgramInUse::question() {
    return toldProgram[0] != '\0' ? toldProgram : nullptr;
}

} // namespace ol
