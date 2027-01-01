#pragma once

#include "ol/menu.hpp"

/*
 * The language of the menu. The texts in the code are English, and are looked up in the file of the chosen language
 * when they are shown: see LANGUAGES.md. Put the page somewhere in your menu to let the player choose:
 *
 *     Submenu("Language", languagePage),
 *
 * The labels, explanations, names and messages that you give to the menu are looked up by themselves. What is not a
 * text of the menu has to be a Name, such as Action(Name{song.title}, play). To put a text together, use write() of
 * TextWriter, and ShownWriter for what you draw yourself. Settings, ids and what other programs get stay in English.
 */

namespace ol {

/* The languages that are there. */
extern Page languagePage;

} // namespace ol
