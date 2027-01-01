#pragma once

#include "core/nav.hpp"
#include "ol/theme.hpp"

/* The picture of the selected item, on a card beside the menu. The card belongs to the view; the
 * picture is a texture the game loads on request, drawn on top by the tick. */

namespace ol {

void resetPreview();

/* Call once per game frame, after the menu has moved. The picture fades with it. */
void updatePreview(const Navigation &navigation, const Theme &theme, float opacity);

/* Whether the selected item has a picture, which may still be loading. */
bool isPreviewVisible();

/* The name of the selected item's picture when it is one of the player, which GFx shows, or 0. */
uint64_t ownPreview();

/* What stands under the picture. It stays the same while the menu fades out. */
const PictureFacts &pictureFacts();

enum class PictureState : uint8_t { Missing, Loading, Loaded };

/* Loads any picture of the game and keeps it for a few frames. Call it again until it is there. */
PictureState loadPicture(uint64_t name);

/* The game's texture of a picture that is loaded, for this frame. 0 when the game does not tell. */
uintptr_t textureOf(uint64_t name);

/* An entry in the game's list of what scripts draw. */
struct Drawing {
    uint64_t data[10];
};

/* The picture as it was drawn last. Returns false when there is none. */
bool lastPreviewDrawing(Drawing &out);

/* Render side: puts the picture in the frame that is being drawn, unless it is already there. */
void restorePreview(const Drawing &drawing);

} // namespace ol
