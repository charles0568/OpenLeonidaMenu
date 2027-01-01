#include "core/play.hpp"

#include "core/atomic.hpp"
#include "ol/game.hpp"
#include "ol/native.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

int32_t settledFrames;
bool ready;
bool wasPaused;
Atomic<uint64_t> lastUpdate; /* microseconds */

} // namespace

void resetPlay() {
    settledFrames = 0;
    ready = false;
}

void updatePlay() {
    wasPaused = isGamePaused();
    lastUpdate.store(clockMicroseconds());
    /* The focus returns to the player a few frames before the warp to the save position starts. */
    constexpr int32_t settleFrames = 30;
    if (addresses::playerPed.variable<uintptr_t>() == 0 || addresses::loading.variable<int32_t>() != 0) {
        resetPlay();
        return;
    }
    /* Scripts also move the focus and warp the player during play, so these only count once. */
    if (ready) {
        return;
    }
    const bool settled = addresses::focus.variable<int32_t>() == 0 && addresses::warp.variable<uint8_t>() == 0;
    settledFrames = settled ? settledFrames + 1 : 0;
    ready = settledFrames >= settleFrames;
}

bool isGamePaused() {
    constexpr uint64_t longestFrame = 300'000; /* microseconds */
    return clockMicroseconds() - lastUpdate.load() > longestFrame;
}

bool wasGamePaused() {
    return wasPaused;
}

bool isPlayerAlive() {
    return !natives::entityHealth.isKnown() || Player::current().isAlive();
}

bool isInPlay() {
    return ready;
}

} // namespace ol
