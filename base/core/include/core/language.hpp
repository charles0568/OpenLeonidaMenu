#pragma once

#include "core/language_box.hpp"
#include "ol/language.hpp"
#include "ol/settings.hpp"

namespace ol {

/* The file of the chosen language, or empty until the player chooses one. */
extern char chosenLanguage[LanguageName::fileSize];

void resetLanguage();

/* Every frame: gets the texts of the chosen language when that changed. Until they are there, and while the game does
 * not have the letters for them, the menu is in English. */
void updateLanguage();

/* Whether the game has the letters of a text. Goes by the last time the player was in play, so it can be asked at any
 * time. */
bool hasLettersFor(const char *text);

} // namespace ol
