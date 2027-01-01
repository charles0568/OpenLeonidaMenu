#pragma once

#include "ol/types.hpp"

namespace ol {

/* How the core has the loader look for a newer version of the menu. Each field is written by one side only. */
struct UpdateBox {
    volatile uint32_t isWanted; /* by the player */
    volatile int32_t newest;    /* as newestVersion() */
};

/* Tells the loader whether the player wants that. Call it once per frame. */
void requestUpdateCheck();

} // namespace ol
