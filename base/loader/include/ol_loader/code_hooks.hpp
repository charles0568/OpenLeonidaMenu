#pragma once

#include <vector>

#include "core/code_hook_box.hpp"
#include "ol_loader/process.hpp"

namespace ol::loader {

/* Puts the hooks in place that the core asks for while the game runs, through the CodeHookBox in the game. */
class CodeHooks {
  public:
    static constexpr size_t trampolineSize = 0x100;
    static constexpr size_t roomSize = trampolineSize * CodeHookBox::capacity;

    /* `room` is memory in the game for the trampolines, which its code can reach with a jump. It is not used for a game
     * that hides its code, where every hook is refused. */
    CodeHooks(const Process &process, uint64_t box, uint64_t room) : process_(process), box_(box), room_(room) {}

    void poll() const;

    /* Whether nobody else has changed the same code since. */
    [[nodiscard]] bool areInPlace() const;

    /* Gives the game its own code back, except where somebody else has changed it. */
    void remove() const;

  private:
    /* A place in the game's code that leads to a trampoline. */
    struct Installed {
        uint64_t place;
        JumpCode before;
        JumpCode after;
    };

    [[nodiscard]] std::vector<Installed> installed() const;
    [[nodiscard]] bool install(const CodeHookBox::Request &request, uint64_t trampoline) const;

    Process process_;
    uint64_t box_;
    uint64_t room_;
};

} // namespace ol::loader
