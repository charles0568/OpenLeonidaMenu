#pragma once

#include "ol/inventory.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"

/* The things that somebody has in their inventory, and how to change them. */

namespace ol {

struct OwnedItem {
    uint8_t unknown1[0x8];
    uintptr_t children;
    uint16_t childCount;
    uint8_t unknown2[0xe];
    uint64_t id[2];
    uint8_t unknown3[0x8];
    uintptr_t info;
    uint32_t slot; /* of what it is in */
    uint32_t state;
    uint8_t unknown4[0x8];
    int32_t place; /* on the body, or negative for a weapon that is not on it */

    static constexpr uint32_t inUse = 1; /* in the state */

    [[nodiscard]] constexpr bool isInUse() const { return (state & inUse) != 0; }
};

static_assert(offsetof(OwnedItem, id) == 0x20, "items must match the game");
static_assert(offsetof(OwnedItem, info) == 0x38, "items must match the game");
static_assert(offsetof(OwnedItem, place) == 0x50, "items must match the game");

/* The item that it is one of. */
inline uint32_t itemOf(const OwnedItem &owned) {
    return memory::read<uint32_t>(owned.info + 0x8);
}

/* Calls `visit` for each item in a list until it returns true. Returns whether it did. */
template <typename Visit> bool visitItems(uintptr_t items, uint32_t count, Visit visit) {
    constexpr uint32_t most = 1024;
    for (uint32_t i = 0; items != 0 && i < count && i < most; i++) {
        const uintptr_t address = memory::readPointer(items + (i * sizeof(uintptr_t)));
        if (address != 0 && visit(memory::read<OwnedItem>(address))) {
            return true;
        }
    }
    return false;
}

template <typename Visit> bool visitChildren(const OwnedItem &of, Visit visit) {
    return visitItems(of.children, of.childCount, visit);
}

/* Starts or stops using an item. It does nothing when that is so already. */
void setInUse(const InventoryData &all, const OwnedItem &item, bool on, uint32_t reason);

/* Several changes that the game makes together, or not at all. */
class InventoryChange {
  public:
    static constexpr uint32_t silent = 0x644afcbe; /* a reason that the game does not announce */

    explicit InventoryChange(const Entity &owner);

    void add(uint32_t item, const OwnedItem &holder, uint32_t slot);
    void remove(const OwnedItem &item);

    /* Returns false when the game refuses. */
    [[nodiscard]] bool commit() const;

    static constexpr auto needs =
        listOf<natives::inventoryChangeBegin, natives::inventoryChangeAdd, natives::inventoryChangeCommit,
               natives::inventoryUseItem, addresses::inventoryOf, addresses::noRequest, addresses::entityObject>;

  private:
    bool isEmpty_ = true;
    int32_t number_ = -1;
};

} // namespace ol
