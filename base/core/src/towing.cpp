#include "ol/towing.hpp"

#include "core/objects.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr uintptr_t flagsPlace = 0x121;
constexpr uint8_t hasHitch = 1U << 0U;
constexpr uint8_t hasHook = 1U << 2U;
constexpr uintptr_t hitchPlace = 0x88;
constexpr uintptr_t hookPlace = 0xd8;

constexpr uintptr_t trailerPlace = 0x108; /* in the hitch */

/* In the hook, which may have several ropes. */
constexpr uintptr_t ropeCountPlace = 0x1c4;
constexpr uintptr_t ropesPlace = 0x1c8;
constexpr uintptr_t ropeSize = 0x280;
constexpr uintptr_t loadPlace = 0xd8; /* in a rope */

/* Whether one of the ropes has this object, or anything for 0. */
bool hasOnRope(uintptr_t hook, uintptr_t object) {
    constexpr uint32_t mostRopes = 8;
    const uint32_t ropes = hook ? memory::read<uint32_t>(hook + ropeCountPlace) : 0;
    const uintptr_t first = hook ? memory::readPointer(hook + ropesPlace) : 0;
    for (uint32_t i = 0; first && i < ropes && i < mostRopes; i++) {
        const uintptr_t load = memory::readPointer(first + (i * ropeSize) + loadPlace);
        if (load && (!object || load == object)) {
            return true;
        }
    }
    return false;
}

} // namespace

Towing Towing::of(const Entity &vehicle) {
    auto *const gearOf = addresses::vehicleTowing.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = vehicle.object();
    const uintptr_t gear = gearOf && object ? gearOf(numberOf(object)) : 0;
    if (!gear) {
        return {};
    }
    const auto flags = memory::read<uint8_t>(gear + flagsPlace);
    return {
        .hitch = (flags & hasHitch) != 0 ? memory::readPointer(gear + hitchPlace) : 0,
        .hook = (flags & hasHook) != 0 ? memory::readPointer(gear + hookPlace) : 0,
    };
}

uintptr_t Towing::trailer() const {
    return hitch ? memory::readPointer(hitch + trailerPlace) : 0;
}

bool Towing::hasLoad() const {
    return hasOnRope(hook, 0);
}

bool Towing::pulls(uintptr_t object) const {
    return object && (trailer() == object || hasOnRope(hook, object));
}

} // namespace ol
