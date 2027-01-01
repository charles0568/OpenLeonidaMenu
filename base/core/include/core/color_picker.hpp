#pragma once

#include "core/nav.hpp"

/*
 * The panel beside the menu where the player picks a color.
 *
 * The left stick and the D-pad move in the field, where a color is stronger to the right and brighter to the top. L1
 * and R1 go to another hue. Square types one, Triangle takes one that was used before, Cross keeps the color and Circle
 * puts the old one back.
 *
 * The color of the row changes with every step. It only stays when the player keeps it: whatever else closes the menu
 * or leaves its page puts the old one back.
 */

namespace ol {

/* The colors that the player kept last, the latest first. Each is one more than the color, and 0 is an empty place. */
inline constexpr int32_t mostRecentColors = 6;
extern uint32_t recentColors[mostRecentColors];

/* What is on the screen of it. */
struct ColorPickerView {
    bool isOpen = false;
    char title[96];
    char oldText[24];
    char newText[24];
    uint32_t oldColor = noColor; /* none for a row that had no color */
    uint32_t newColor = 0;
    float hue = 0.0F; /* the places of the markers, from 0 to 1 and from the left and the top */
    float x = 0.0F;
    float y = 0.0F;
    uint32_t hueColor = 0; /* the strongest and brightest one of this hue */
    int32_t recentCount = 0;
    int32_t recentPlace = 0; /* of the one that was taken last, or -1 */
    uint32_t recent[mostRecentColors] = {};
};

void resetColorPicker();
bool isPickingColor();

/* Starts for the row under the cursor. `path` is where the row is, for the ones that were used last. */
void pickColor(const Item &item, const RowPath &path, const Navigation &navigation);

/* The same for a row anywhere in the menu, once the menu is open on its page. */
void requestColorPicker(const RowPath &path);
void followColorRequest(const Navigation &navigation);

/* One frame of the controller. A color that the player kept is something that they did with the row. */
NavigationEvents updateColorPicker(const Input &input, float seconds);

/* Closes it without keeping the color. */
void cancelColorPicker();

/* The same when the menu is closed or shows something else. Call it after all that can do that, and before the settings
 * are saved. */
void followMenuWithColorPicker(const Navigation &navigation);

/* What the menu and the game do not get while it is open. */
uint32_t colorPickerButtons();

/* For the hints. */
bool canTypeColor();
bool hasRecentColors();

void fillColorPicker(ColorPickerView &out);

} // namespace ol
