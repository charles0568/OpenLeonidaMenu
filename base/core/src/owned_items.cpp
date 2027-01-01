#include "core/owned_items.hpp"

#include "core/request.hpp"

namespace ol {

namespace {

/* Scripts mark each change with a class, of which the game only looks at the id. */
struct ChangeClass {
    uint64_t unknown[2];
    uint64_t id;
};

constexpr ChangeClass additionClass = {.unknown = {}, .id = 0xd21b3990df027728};
constexpr ChangeClass removalClass = {.unknown = {}, .id = 0x5c1d1191fbc36cf7};

/* An id as scripts have it, with the halves of each number swapped. */
struct ScriptId {
    uint32_t parts[4] = {};
};

ScriptId scriptIdOf(const OwnedItem &item) {
    return {
        .parts =
            {
                static_cast<uint32_t>(item.id[0] >> 32U),
                static_cast<uint32_t>(item.id[0]),
                static_cast<uint32_t>(item.id[1] >> 32U),
                static_cast<uint32_t>(item.id[1]),
            },
    };
}

struct Addition {
    const ChangeClass *type = &additionClass;
    uint32_t reason = InventoryChange::silent;
    uint32_t unknown1[6] = {};
    uint32_t item = 0;
    int32_t amount = 1;
    ScriptId parent = {};
    uint32_t slot = 0;
    uint32_t unknown2[2] = {};
    uintptr_t unknown3 = 0;
};

struct Removal {
    const ChangeClass *type = &removalClass;
    uint32_t reason = InventoryChange::silent;
    uint32_t unknown[2] = {};
    uint32_t item = 0;
    ScriptId id = {};
    int64_t amount = 1;
};

static_assert(offsetof(Addition, item) == 0x24, "changes must match the game");
static_assert(offsetof(Addition, slot) == 0x3c, "changes must match the game");
static_assert(sizeof(Addition) == 0x50, "changes must match the game");
static_assert(offsetof(Removal, id) == 0x18, "changes must match the game");
static_assert(sizeof(Removal) == 0x30, "changes must match the game");

} // namespace

void setInUse(const InventoryData &all, const OwnedItem &item, bool on, uint32_t reason) {
    static ScriptId id;
    id = scriptIdOf(item);
    natives::inventoryUseItem.call(all.owner, &id, on, reason);
}

InventoryChange::InventoryChange(const Entity &owner) {
    if (const InventoryData *all = Inventory(owner).data(); all && areKnown(ol::needs<needs>)) {
        number_ = natives::inventoryChangeBegin.call<int32_t>(all->owner, silent, -1);
    }
}

void InventoryChange::add(uint32_t item, const OwnedItem &holder, uint32_t slot) {
    static Addition change;
    if (number_ >= 0) {
        change = {.item = item, .parent = scriptIdOf(holder), .slot = slot};
        natives::inventoryChangeAdd.call(number_, &change);
        isEmpty_ = false;
    }
}

void InventoryChange::remove(const OwnedItem &item) {
    static Removal change;
    if (number_ >= 0) {
        change = {.item = itemOf(item), .id = scriptIdOf(item)};
        natives::inventoryChangeAdd.call(number_, &change);
        isEmpty_ = false;
    }
}

bool InventoryChange::commit() const {
    if (number_ < 0) {
        return false;
    }
    const auto request = natives::inventoryChangeCommit.call<uint32_t>(number_);
    return isEmpty_ || isAccepted(request);
}

} // namespace ol
