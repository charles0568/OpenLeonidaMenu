#include "core/external_pad.hpp"

#include "core/atomic.hpp"
#include "core/host.hpp"
#include "core/notice.hpp"
#include "core/shared.hpp"
#include "ol/theme.hpp"

namespace ol {

namespace {

constexpr int32_t noController = -1;
constexpr uint8_t middle = 128;

/* The game may read several controllers. Only one of them gets the buttons, or each would do the same. */
Atomic<int32_t> chosen{noController};
Atomic<int32_t> readsOfOthers; /* since the chosen one was read last */

Atomic<uint32_t> lastBeat;
Atomic<int32_t> readsSinceBeat;
bool wasConnected;

ExternalPadBox &box() {
    return host()->shared->externalPad;
}

void allowAsChosen() {
    box().isAllowed = config.externalInput ? 1 : 0;
}

bool isChosen(int32_t id) {
    constexpr int32_t mostReads = 120;
    if (id == chosen.load()) {
        readsOfOthers.store(0);
        return true;
    }
    const int32_t reads = readsOfOthers.load();
    if (chosen.load() != noController && reads < mostReads) {
        readsOfOthers.store(reads + 1);
        return false;
    }
    chosen.store(id);
    readsOfOthers.store(0);
    return true;
}

/* Without the loader, nobody would let go of the buttons. */
bool isLoaderThere() {
    constexpr int32_t mostReads = 240;
    const uint32_t beat = box().beat;
    if (lastBeat.exchange(beat) != beat) {
        readsSinceBeat.store(0);
        return true;
    }
    const int32_t reads = readsSinceBeat.load();
    if (reads >= mostReads) {
        return false;
    }
    readsSinceBeat.store(reads + 1);
    return true;
}

int32_t wayFromMiddle(uint8_t place) {
    return place < middle ? middle - place : place - middle;
}

/* How far a stick is moved, along the way on which it is moved the most. */
int32_t wayFromMiddle(uint8_t x, uint8_t y) {
    const int32_t wayX = wayFromMiddle(x);
    const int32_t wayY = wayFromMiddle(y);
    return wayX > wayY ? wayX : wayY;
}

void addTrigger(uint8_t &pull, uint8_t other) {
    pull = other > pull ? other : pull;
}

/* Whichever is moved further. */
void addStick(uint8_t &x, uint8_t &y, uint8_t otherX, uint8_t otherY) {
    if (wayFromMiddle(otherX, otherY) > wayFromMiddle(x, y)) {
        x = otherX;
        y = otherY;
    }
}

} // namespace

void resetExternalPad() {
    chosen.store(noController);
    readsOfOthers.store(0);
    readsSinceBeat.store(0);
    wasConnected = false;
}

void updateExternalPad() {
    allowAsChosen();
    const bool isConnected = box().state.isConnected;
    if (isConnected && !wasConnected) {
        showNotice("An external controller is connected");
    }
    wasConnected = isConnected;
}

void addExternalPad(GamePad &pad, int32_t controllerId) {
    allowAsChosen();
    const ExternalPadBox::State from = box().state;
    if (!from.isConnected || box().isAllowed == 0 || !isChosen(controllerId) || !isLoaderThere()) {
        return;
    }
    if (!pad.isConnected) {
        pad.buttons = 0;
        pad.leftX = pad.leftY = pad.rightX = pad.rightY = middle;
        pad.l2 = pad.r2 = 0;
        pad.isConnected = true;
    }
    pad.buttons |= from.buttons;
    addStick(pad.leftX, pad.leftY, from.leftX, from.leftY);
    addStick(pad.rightX, pad.rightY, from.rightX, from.rightY);
    addTrigger(pad.l2, from.l2);
    addTrigger(pad.r2, from.r2);
}

} // namespace ol
