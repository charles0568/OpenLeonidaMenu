#pragma once

#include "ol/types.hpp"

namespace ol {

/* The stations of the player, which the loader finds in the music folder. Only the loader writes here. */
struct StationBox {
    static constexpr int32_t most = 8;
    static constexpr int32_t nameSize = 64;
    static constexpr int32_t pictureSide = 256;
    static constexpr int32_t pictureSize = pictureSide * pictureSide * 3; /* RGB */

    struct Station {
        char name[nameSize]; /* of its folder; empty for the songs that are in none */
        uint32_t songCount;
        uint32_t picture; /* 0 until it is there, and another number for each picture */
    };

    uint32_t count;
    Station stations[most];
    uint8_t pictures[most][pictureSize];
};

} // namespace ol
