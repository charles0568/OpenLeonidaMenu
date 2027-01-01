#pragma once

#include <cstdint>
#include <vector>

namespace ol::loader {

/* A record in the colors of the menu, for a station without a picture. A square with three bytes for each pixel. */
std::vector<uint8_t> recordPicture(uint32_t side);

} // namespace ol::loader
