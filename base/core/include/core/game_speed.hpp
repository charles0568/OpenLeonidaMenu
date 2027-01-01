#pragma once

/* Slow motion, for World::slowDown. The game multiplies the length of each frame by the lowest of some numbers. One of
 * them is for scripts, and this changes only that one. */

namespace ol {

void resetGameSpeed();

/* Applies what was asked for in this frame. Call it once per frame, after everything that may ask. Without `canSlow`,
 * the game gets its own speed back in any case. */
void updateGameSpeed(bool canSlow);

/* The same for when no frame comes that could do it, such as in the pause menu. Any thread may call it at any time. */
void endStaleSlowMotion();

} // namespace ol
