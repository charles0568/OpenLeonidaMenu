#pragma once

#include "core/host.hpp"
#include "core/images.hpp"
#include "ol/settings.hpp"
#include "ol/theme.hpp"

/* The themes to choose from: the built-in ones, and behind them those that the player put on the console. */

namespace ol {

/* Makes themeNames. Before the settings are loaded, which may name one of them. */
void resetThemes();

/* Saves any theme by its name. When it is gone, a theme of the player stays in the list and looks like the first one.
 */
extern const ChoiceText themeText;

/* What a theme of the list says, without the settings of the player. */
const Look &lookOfTheme(int32_t place);

/* Asks for the picture of the theme when it changed. Call it once per frame. */
void updateHeader();

/* The number of the picture that the menu shows. It is never 0, and always another one for another picture. */
uint32_t currentHeader();
NumberedUrl headerUrl(uint32_t number);

/* The picture with this URL, or an empty one when it is not there, or not any more. */
Picture headerAt(const char *url);

} // namespace ol
