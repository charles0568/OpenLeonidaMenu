#pragma once

#include "ol/message.hpp"
#include "ol/types.hpp"

namespace ol {

/* The running game, such as "01.003.001" and "PPSA01547". */
const char *gameVersion();
const char *gameTitle();

/* True from the moment the player can play until the next loading screen. */
bool isInPlay();

/* Game frames since the menu was loaded. */
uint32_t frameNumber();

/* The same at 30 frames per second, whatever the game has: for a wait that should take as long on every console. It
 * goes up by at most one in a frame, so the game also gets its frames when it was slow or stood still. */
uint32_t pacedFrames();

/* How long the last frame took. */
float frameSeconds();

/* Microseconds since the game started, or 0 without a clock. */
uint64_t clockMicroseconds();

/* In degrees Celsius, or 0 while it is not known. The chip is the CPU and the GPU together. */
int32_t cpuTemperature();
int32_t chipTemperature();

/* Of the console's fan in percent of what it can do, or 0 while it is not known. */
int32_t fanSpeed();

/* Shows a text at once: at the menu, or where that would be while it is closed. It takes the place of the last one.
 *
 * A text with the codes of the game, such as ~b~ (blue), ~s~ (normal) and ~n~ (new line), goes to the game's own help
 * box instead. That shows one after the other, so it can take a while. Returns false while it cannot be shown. For why
 * something did not work, see showProblem in feedback.hpp. */
bool showHelp(const Message &message);

} // namespace ol
