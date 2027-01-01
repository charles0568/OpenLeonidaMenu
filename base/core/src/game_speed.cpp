#include "core/game_speed.hpp"

#include "core/atomic.hpp"
#include "core/play.hpp"
#include "ol/memory.hpp"
#include "ol/world.hpp"

namespace ol {

namespace {

constexpr float normal = 1.0F;

float asked = normal; /* in this frame */

/* The number for scripts. */
Gate gate; /* to all below */
bool isSlowed;
float ours; /* what is there now, while it is slowed */
float own;  /* what the game wants there */

void slowTo(float scale) {
    const Gate::Pass pass = gate.enter();
    if (!pass || (!isSlowed && scale >= normal)) {
        return;
    }
    const uintptr_t place = addresses::scriptTimeScale.get();
    if (place == 0) {
        return;
    }
    const auto now = memory::read<float>(place);
    if (!isSlowed || now != ours) {
        own = now;
    }
    isSlowed = scale < normal;
    ours = isSlowed && scale < own ? scale : own;
    memory::write<float>(place, ours);
}

} // namespace

void World::slowDown(float scale) {
    const float wanted = scale < slowest ? slowest : scale;
    asked = wanted < asked ? wanted : asked;
}

void resetGameSpeed() {
    gate.reset();
    asked = normal;
    isSlowed = false;
}

void updateGameSpeed(bool canSlow) {
    slowTo(canSlow ? asked : normal);
    asked = normal;
}

void endStaleSlowMotion() {
    if (isGamePaused()) {
        slowTo(normal);
    }
}

} // namespace ol
