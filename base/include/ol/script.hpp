#pragma once

#include "ol/offsets.hpp"

/*
 * Some of the game's functions belong to a script: what they make is that script's, and some crash when none is
 * running. Usually one is when the menu runs. When none is, the menu takes part in the game's main script for that
 * frame. Only while the game itself has none, such as while a save loads, is there no script. To check for that before
 * such a function:
 *
 *     const ScriptScope script;
 *     if (script) {
 *         menu::natives::cameraCreate.call(...);
 *     }
 *
 * What belongs to a script goes when that script ends. For something that should stay, take the main one, also while
 * another is running:
 *
 *     const ScriptScope script(ScriptScope::Which::Main);
 */

namespace ol {

class ScriptScope {
  public:
    enum class Which : uint8_t { Running, Main };

    explicit ScriptScope(Which which = Which::Running);
    ~ScriptScope();

    ScriptScope(const ScriptScope &) = delete;
    ScriptScope &operator=(const ScriptScope &) = delete;

    /* Whether a script is running now, this one or one that was running already. */
    explicit operator bool() const { return isOn_; }

  private:
    uintptr_t slot_ = 0; /* what this has to put back */
    uintptr_t before_ = 0;
    bool isOn_ = false;
};

/* The number of the script that is running, or 0. */
uint32_t runningScript();

} // namespace ol
