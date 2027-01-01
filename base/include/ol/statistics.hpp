#pragma once

#include "ol/memory.hpp"

/* Numbers that the game keeps in lists, such as how heavy a weapon is and how many rounds a magazine holds. */

namespace ol {

enum class Statistic : uint32_t {
    Rounds = 0xde83b1ed, /* an int32_t, and the others are a float */
    Weight = 0x9c0e774c,
    DamageFactor = 0x706c839d,
    RangeFactor = 0x45505782,
};

class Statistics {
  public:
    /* Where the game has the count, and the pointer to the list. */
    constexpr Statistics(uintptr_t count, uintptr_t list) : count_(count), list_(list) {}

    template <typename T> [[nodiscard]] T get(Statistic statistic, T otherwise) const {
        const uintptr_t place = find(statistic);
        return place != 0 ? memory::read<T>(place) : otherwise;
    }

  private:
    /* Where its number is, or 0. */
    [[nodiscard]] uintptr_t find(Statistic statistic) const;

    uintptr_t count_;
    uintptr_t list_;
};

} // namespace ol
