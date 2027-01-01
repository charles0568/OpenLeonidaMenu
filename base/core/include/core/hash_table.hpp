#pragma once

#include "ol/memory.hpp"

/* The hash tables that the game reads from its files. */

namespace ol {

/* Where a table is. */
struct HashTablePlace {
    uint32_t groups; /* a power of two */
    uint32_t entries;
    uintptr_t first;
};

/* The low 7 bits of a key are its tag, and the bits above choose the group it is in. `Slot` is what the game has for
 * one entry, which starts with its key. */
template <typename Slot> class HashTable {
  public:
    static constexpr uint32_t slotsPerGroup = 16;

    struct Group {
        static constexpr uint8_t empty = 0x80;

        uint8_t tags[slotsPerGroup];
        Slot slots[slotsPerGroup];
    };

    constexpr HashTable(uintptr_t first, uint32_t groups) : first_(first), groups_(groups) {}

    /* Stays empty when there is no table at that place. */
    explicit constexpr HashTable(const HashTablePlace &place) {
        const bool isPowerOfTwo = (place.groups & (place.groups - 1)) == 0;
        const bool isTable = isPowerOfTwo && place.groups <= mostGroups;
        if (isTable && place.first != 0 && place.entries <= place.groups * slotsPerGroup) {
            first_ = place.first;
            groups_ = place.groups;
        }
    }

    [[nodiscard]] constexpr uintptr_t first() const { return first_; }
    [[nodiscard]] constexpr uint32_t groups() const { return groups_; }

    /* Where an entry is, or 0. */
    struct Place {
        uintptr_t tag = 0;
        uintptr_t slot = 0;
    };

    [[nodiscard]] Place placeOf(uint32_t key) const {
        return search(key, [key](const Group &group, uint32_t slot) {
            return group.tags[slot] == (key & 0x7fU) && group.slots[slot].key == key;
        });
    }

    /* Where a new entry with this key belongs. */
    [[nodiscard]] Place freePlaceFor(uint32_t key) const {
        return search(key, [](const Group &group, uint32_t slot) { return group.tags[slot] == Group::empty; });
    }

    /* The entry with this key, or one that is all 0. */
    [[nodiscard]] Slot find(uint32_t key) const {
        const Place place = placeOf(key);
        return place.slot != 0 ? memory::read<Slot>(place.slot) : Slot{};
    }

  private:
    static constexpr uint32_t mostGroups = 0x10000;

    /* Goes through the groups that an entry with this key can be in, until one that is not full. */
    template <typename Matches> [[nodiscard]] Place search(uint32_t key, const Matches &matches) const {
        for (uint32_t i = 0; i < groups_; i++) {
            const uintptr_t place = first_ + ((((key >> 7U) + i) & (groups_ - 1)) * sizeof(Group));
            const auto group = memory::read<Group>(place);
            bool isFull = true;
            for (uint32_t slot = 0; slot < slotsPerGroup; slot++) {
                if (matches(group, slot)) {
                    return {.tag = place + slot, .slot = place + offsetof(Group, slots) + (slot * sizeof(Slot))};
                }
                isFull = isFull && group.tags[slot] != Group::empty;
            }
            if (!isFull) {
                break;
            }
        }
        return {};
    }

    uintptr_t first_ = 0;
    uint32_t groups_ = 0;
};

} // namespace ol
