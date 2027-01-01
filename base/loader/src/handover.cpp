#include "ol_loader/handover.hpp"

#include <atomic>
#include <cstddef>

#include "ol_loader/log.hpp"

namespace ol::loader {

/* The core writes the other field and reads this one, so neither may be seen before its turn. */
void Handover::ask(bool isAsked) const {
    const uint32_t value = isAsked ? 1 : 0;
    static_cast<void>(process_.write(box_ + offsetof(LeaveBox, isAsked), bytesOf(value)));
    std::atomic_thread_fence(std::memory_order_seq_cst);
}

LeaveBox::Stage Handover::stage() const {
    return process_.read<Stage>(box_ + offsetof(LeaveBox, stage)).value_or(Stage::Here);
}

void Handover::begin() {
    if (!codeHooks_.areInPlace()) {
        log("handover: another tool changed the same code as the menu, which cannot leave");
        lock_.refuse(LoaderLock::Refusal::CodeChanged);
        return;
    }
    if (Clock::now() >= quietUntil_) {
        log("handover: another loader wants to take over");
    }
    ask(true);
    deadline_ = Clock::now() + patience_;
    step_ = Step::Asking;
}

/* The core may begin in the very moment in which this gives up. The next poll sees that. */
void Handover::waitForCore() {
    if (stage() != Stage::Here) {
        lock_.tellLeaving();
        step_ = Step::Leaving;
        return;
    }
    if (Clock::now() < deadline_ && lock_.isAsked()) {
        return;
    }
    ask(false);
    if (stage() == Stage::Here) {
        giveUp();
    }
}

void Handover::giveUp() {
    constexpr std::chrono::seconds betweenRequests{2};
    if (Clock::now() >= quietUntil_) {
        log("handover: the core does not answer, the menu stays until the game goes on");
    }
    quietUntil_ = Clock::now() + patience_ + betweenRequests;
    lock_.refuse(LoaderLock::Refusal::NotNow);
    step_ = Step::Idle;
}

bool Handover::poll() {
    if (step_ == Step::Idle && lock_.isAsked()) {
        begin();
    }
    if (step_ == Step::Asking) {
        waitForCore();
    }
    if (step_ != Step::Leaving) {
        return false;
    }
    const Stage now = stage();
    if (now == Stage::Here) { /* it noticed in time that it was not asked any more */
        giveUp();
    }
    if (now != Stage::Gone) {
        return false;
    }
    codeHooks_.remove();
    hooks_.remove();
    step_ = Step::Done;
    return true;
}

} // namespace ol::loader
