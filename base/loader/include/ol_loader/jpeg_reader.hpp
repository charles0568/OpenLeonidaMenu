#pragma once

#include <cstdint>
#include <span>

#include "ol_loader/picture.hpp"

namespace ol::loader {

/* Whether a file starts as a JPEG does. */
bool isJpeg(std::span<const uint8_t> bytes);

/* Reads an ordinary or progressive JPEG, in colour or in shades of grey, that is not larger than mostPictureSide and
 * mostPicturePixels say. */
PictureFile readJpeg(std::span<const uint8_t> bytes);

} // namespace ol::loader
