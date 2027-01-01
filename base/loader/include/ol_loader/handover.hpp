#pragma once

#include <chrono>
#include <cstdint>

#include "core/shared.hpp"
#include "ol_loader/code_hooks.hpp"
#include "ol_loader/inject.hpp"
#include "ol_loader/loader_lock.hpp"

namespace ol::loader {

/*
 * Makes room for another loader when one asks for it. First the core lets go of the game, then the game gets back what
 * its hooks replaced. The memory of the core stays, as a thread of the game may still be in it.
 *
 * Until the core begins to leave, everything can be taken back, and the menu goes on as if nothing had happened.
 */
class Handover {
  public:
    /* For the core to begin. It only runs while the player is in the game. */
    static constexpr std::chrono::milliseconds usualPatience{5000};

    Handover(LoaderLock &lock, const Process &process, uint64_t box, const Hooks &hooks, const CodeHooks &codeHooks,
             std::chrono::milliseconds patience = usualPatience)
        : lock_(lock), process_(process), box_(box), hooks_(hooks), codeHooks_(codeHooks), patience_(patience) {}

    /* Never waits. Call it often. Returns true once when the game does not use the core any more. */
    bool poll();

  private:
    using Clock = std::chrono::steady_clock;
    using Stage = LeaveBox::Stage;
    enum class Step : uint8_t { Idle, Asking, Leaving, Done };

    void begin();
    void waitForCore();
    void giveUp();
    void ask(bool isAsked) const;
    [[nodiscard]] Stage stage() const;

    LoaderLock &lock_;
    const Process &process_;
    uint64_t box_; /* the LeaveBox */
    const Hooks &hooks_;
    const CodeHooks &codeHooks_;
    std::chrono::milliseconds patience_;
    Step step_ = Step::Idle;
    Clock::time_point deadline_;
    Clock::time_point quietUntil_; /* for the log, as the other loader asks again and again */
};

} // namespace ol::loader
