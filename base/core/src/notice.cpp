#include "core/notice.hpp"

#include "core/api.hpp"
#include "core/api_pages.hpp"
#include "core/explanation.hpp"
#include "ol/game.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

char notice[200];
char noticeOnScreen[explanationCapacity]; /* the same in the language of the player */
uint64_t shownAt;                         /* microseconds */
uint64_t duration;                        /* the same */
NoticeKind kind;

void endIfOlderThan(uint64_t age) {
    if (clockMicroseconds() - shownAt > age) {
        endNotice();
    }
}

} // namespace

void showNotice(const Message &message, float seconds) {
    if (isOpeningUnseen()) {
        return;
    }
    const char *const last = currentNotice();
    const bool isNew = !last || !sameText(last, message.english());
    TextWriter(notice).append(message.english());
    TextWriter(noticeOnScreen).append(message.shown());
    shownAt = clockMicroseconds();
    duration = static_cast<uint64_t>(seconds * 1e6F);
    kind = NoticeKind::News;
    noteMessage(notice, isNew);
}

void showProblemNotice(const Message &message) {
    showNotice(message);
    if (currentNotice()) {
        kind = NoticeKind::Problem;
    }
}

NoticeKind noticeKind() {
    return currentNotice() ? kind : NoticeKind::None;
}

float noticeFlash() {
    constexpr float longest = 0.4F; /* seconds */
    if (!currentNotice()) {
        return 0.0F;
    }
    const float age = static_cast<float>(clockMicroseconds() - shownAt) * 1e-6F;
    return age < longest ? 1.0F - (age / longest) : 0.0F;
}

const char *currentNotice() {
    if (notice[0] != '\0' && clockMicroseconds() - shownAt > duration) {
        endNotice();
    }
    return notice[0] != '\0' ? notice : nullptr;
}

const char *shownNotice() {
    return currentNotice() ? noticeOnScreen : nullptr;
}

void endReadNotice() {
    constexpr uint64_t readAfter = 1'500'000; /* microseconds */
    endIfOlderThan(readAfter);
}

void endNoticeOfMenu() {
    constexpr uint64_t justNow = 100'000; /* microseconds */
    endIfOlderThan(justNow);
}

void endNotice() {
    notice[0] = '\0';
}

} // namespace ol
