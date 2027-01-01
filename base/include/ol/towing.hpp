#pragma once

#include "ol/entity.hpp"

namespace ol {

/* What a vehicle can tow with, in the memory of the game. The addresses are 0 for what it does not have. */
struct Towing {
    uintptr_t hitch = 0; /* for a trailer */
    uintptr_t hook = 0;  /* of a tow truck or a helicopter */

    static Towing of(const Entity &vehicle);

    friend constexpr bool operator==(const Towing &a, const Towing &b) = default;

    /* The object of the trailer, or 0. */
    [[nodiscard]] uintptr_t trailer() const;

    /* Whether something hangs on the hook. */
    [[nodiscard]] bool hasLoad() const;

    /* Whether this object hangs on either of them right now. */
    [[nodiscard]] bool pulls(uintptr_t object) const;

    /* In the hitch: 1 when the game does not let go of a trailer that tips over. */
    static constexpr uintptr_t trailerStays = 0x110;

    static constexpr auto needs = listOf<addresses::vehicleTowing, addresses::entityObject>;
};

} // namespace ol
