#pragma once

#include "core/nav.hpp"

/* What other programs do with the menu, through the ApiBox of the shared block. */

namespace ol {

void resetApi();

/* Counts a turn of the menu, `ofGame` frames of the game after the last one. */
void countFrames(uint32_t ofGame);

/* Lets the loader close the connections to them. It opens again with the next updateApi. */
void closeApi();

/* Answers what was asked, and tells what happened. Call it once per game frame, after the player had their turn.
 * Returns whether the menu was closed. */
bool updateApi(Navigation &navigation, bool canShow);

/* What another program pressed since the last frame. It is for the menu only: neither the game nor a feature may see
 * it. */
uint32_t takeApiButtons();

/* The player is told something. A text that is on the screen already is not new. */
void noteMessage(const char *text, bool isNew);

} // namespace ol
