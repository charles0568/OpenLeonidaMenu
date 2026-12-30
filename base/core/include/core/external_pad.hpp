#pragma once

#include "ol/types.hpp"

namespace ol {

/*
 * A controller that is a program on the network. The loader has the connection, and writes here what the program holds
 * down. That works in the pause menu too, where the core does not run. Each field is written by one side only.
 */
struct ExternalPadBox {
    /* As the console has it: the sticks are centered at 128. */
    struct State {
        uint32_t buttons;
        uint8_t leftX;
        uint8_t leftY;
        uint8_t rightX;
        uint8_t rightY;
        uint8_t l2;
        uint8_t r2;
        bool isConnected;

        bool operator==(const State &) const = default;
    };

    uint32_t isAllowed; /* by the player */
    State state;
    uint32_t beat; /* goes on changing, or else the loader is gone */
};

/* The start of what the console tells the game about a controller. */
struct GamePad {
    uint32_t buttons;
    uint8_t leftX;
    uint8_t leftY;
    uint8_t rightX;
    uint8_t rightY;
    uint8_t l2;
    uint8_t r2;
    uint8_t unknown[0x42];
    bool isConnected;
};
static_assert(__builtin_offsetof(GamePad, isConnected) == 0x4c);

void resetExternalPad();

/* Tells the loader whether the player allows it, and the player when there is a new one. Call it once per frame. */
void updateExternalPad();

/* Adds what the program holds down to the controller that the game just read. Possibly on another thread, and also
 * while the game stands still because it has no controller. */
void addExternalPad(GamePad &pad, int32_t controllerId);

} // namespace ol
