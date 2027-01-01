#pragma once

#include <cstdint>
#include <span>

#include "ol_loader/picture.hpp"

namespace ol::loader {

/* Reads a PNG with 8 bits per color, or with a palette of 8 bits, that is not interlaced and not larger than
 * mostPictureSide and mostPicturePixels say. */
PictureFile readPng(std::span<const uint8_t> bytes);

} // namespace ol::loader
