#pragma once

#include "core/host.hpp"
#include "core/images.hpp"

/* The pictures of the player's radio stations. A page names them like the game's textures, but GFx shows them. */

namespace ol {

/* The name of the picture with a number of the StationBox, which no texture of the game has. 0 for no picture. */
uint64_t ownPictureName(uint32_t number);
bool isOwnPicture(uint64_t name);

/* As the game writes the URL of a texture that has its dictionary for itself. */
NumberedUrl ownPictureUrl(uint64_t name);

/* The picture with this name or URL, or an empty one when it is not there, or not any more. */
Picture ownPicture(uint64_t name);
Picture ownPictureAt(const char *url);

/* From then on the game also finds them where it looks for a texture by its name. */
void lendOwnPictures();

} // namespace ol
