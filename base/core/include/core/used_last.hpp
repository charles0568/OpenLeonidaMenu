#pragma once

#include "core/nav.hpp"
#include "core/origin.hpp"

/* Which rows the player used last, for quick access: on a page of the menu, by a hotkey or on the wheel. What other
 * programs do with a row does not count. */

namespace ol {

/* The path to remember for a row that is about to be used. Empty for one that has none, and for the settings of the
 * hotkeys and the wheel. */
RowPath usedPathOf(const RowPath &path, const PageRow &row);

/* Puts it first, unless the row only asked whether the player is sure. An empty path does nothing. */
void noteUse(const RowPath &path);

/* After the navigation: what the player did in this frame. A number or a choice only counts once the player leaves its
 * row, and when it is another one than before. */
void noteUses(const Navigation &navigation, const NavigationEvents &events);

/* As if the player left the row. */
void endUse();

void resetUses();

} // namespace ol
