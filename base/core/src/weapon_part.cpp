#include "ol/weapon_part.hpp"

#include "core/asset_table.hpp"
#include "core/item_catalog.hpp"
#include "core/item_text.hpp"
#include "core/owned_items.hpp"
#include "core/swatch.hpp"
#include "ol/game_text.hpp"
#include "ol/inventory.hpp"
#include "ol/memory.hpp"
#include "ol/statistics.hpp"

namespace ol {

namespace {

constexpr uint32_t mostSlots = 64; /* of one gun */

constexpr int32_t inHands = 0; /* the place of an item */

/* --- Parts -------------------------------------------------------------------------------------- */

struct KindTag {
    uint32_t tag;
    WeaponPartKind kind;
};

/* What the game marks attachments with. Some have several of these, and the first one counts. */
constexpr KindTag kindTags[] = {
    {.tag = 0xd8fb41ab, .kind = WeaponPartKind::Optic},     {.tag = 0x526db5aa, .kind = WeaponPartKind::Sights},
    {.tag = 0x862fea23, .kind = WeaponPartKind::Muzzle},    {.tag = 0xa2f2410c, .kind = WeaponPartKind::Barrel},
    {.tag = 0x79ff1c54, .kind = WeaponPartKind::Magazine},  {.tag = 0x32615483, .kind = WeaponPartKind::Magwell},
    {.tag = 0x4461aa29, .kind = WeaponPartKind::Stock},     {.tag = 0x85b25a13, .kind = WeaponPartKind::Grip},
    {.tag = 0x7b71efea, .kind = WeaponPartKind::Foregrip},  {.tag = 0x29c82683, .kind = WeaponPartKind::Light},
    {.tag = 0x66d7c874, .kind = WeaponPartKind::Light},     {.tag = 0xbf529e34, .kind = WeaponPartKind::Trigger},
    {.tag = 0xe748fb68, .kind = WeaponPartKind::Handguard}, {.tag = 0xb1ca3770, .kind = WeaponPartKind::Handguard},
    {.tag = 0xad1c2c84, .kind = WeaponPartKind::Handguard}, {.tag = 0x46c7ca83, .kind = WeaponPartKind::Handguard},
    {.tag = 0x6e818a20, .kind = WeaponPartKind::Handguard}, {.tag = 0x6eb313dd, .kind = WeaponPartKind::Handguard},
};

constexpr uint32_t optionalTag = 0x1e05e71f;

constexpr WeaponSlot lookSlots[] = {
    WeaponSlot::Camo,
    WeaponSlot::CamoLayout,
    WeaponSlot::Wood,
    WeaponSlot::Reticle,
    WeaponSlot::PrimaryMetalColour,
    WeaponSlot::SecondaryMetalColour,
    WeaponSlot::TertiaryMetalColour,
    WeaponSlot::InnerMetalColour,
    WeaponSlot::PrimaryPolymerColour,
    WeaponSlot::SecondaryPolymerColour,
    WeaponSlot::PrimaryMetalFinish,
    WeaponSlot::SecondaryMetalFinish,
    WeaponSlot::TertiaryMetalFinish,
    WeaponSlot::InnerMetalFinish,
    WeaponSlot::PrimaryPolymerFinish,
    WeaponSlot::SecondaryPolymerFinish,
};

bool contains(List<const WeaponSlot> slots, WeaponSlot slot) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const WeaponSlot other : slots) {
        if (other == slot) {
            return true;
        }
    }
    return false;
}

WeaponPart read(const CatalogItem &item, WeaponSlot slot) {
    WeaponPart part = {.id = item.id, .slot = slot};
    if (item.group == ItemGroup::Look) {
        part.kind = contains(lookSlots, slot) ? WeaponPartKind::Look : WeaponPartKind::Signature;
        part.isOptional = true;
        return part;
    }
    int32_t best = count(kindTags);
    visitTags(item, [&](uint32_t tag) {
        part.isOptional = part.isOptional || tag == optionalTag;
        for (int32_t kind = 0; kind < best; kind++) {
            if (kindTags[kind].tag == tag) {
                best = kind;
            }
        }
    });
    if (best < count(kindTags)) {
        part.kind = kindTags[best].kind;
    }
    return part;
}

/* Collects parts in the room that a caller gave. */
class PartWriter {
  public:
    explicit PartWriter(List<WeaponPart> room) : room_(room) {}

    [[nodiscard]] bool isFull() const { return used_ == room_.size(); }
    [[nodiscard]] List<WeaponPart> written() const { return {room_.begin(), used_}; }

    void add(const WeaponPart &part) {
        if (part && !isFull()) {
            room_[used_++] = part;
        }
    }

  private:
    List<WeaponPart> room_;
    int32_t used_ = 0;
};

/* --- The gun ------------------------------------------------------------------------------------ */

/* Whether a weapon is closer at hand than another one. */
bool isCloser(const OwnedItem &item, const OwnedItem &than) {
    if (item.place == inHands || than.place == inHands) {
        return than.place != inHands;
    }
    return item.place > inHands && than.place < inHands;
}

/* What holds the parts of a gun: the item inside it that has slots. Without one, its `info` is 0. Somebody can have the
 * same gun several times, such as one in the hands and one in store, so this takes the one that is closest at hand. */
OwnedItem holderOf(const Entity &owner, Weapon weapon) {
    OwnedItem holder = {};
    const InventoryData *all = Inventory(owner).data();
    if (!all) {
        return holder;
    }
    const ItemCatalog catalog;
    OwnedItem gun = {};
    visitItems(all->items, all->count, [&](const OwnedItem &item) {
        if (itemOf(item) != static_cast<uint32_t>(weapon) || (gun.info != 0 && !isCloser(item, gun))) {
            return false;
        }
        visitChildren(item, [&](const OwnedItem &child) {
            if (memory::read<ItemType>(catalog.find(itemOf(child)).type).slotCount == 0) {
                return false;
            }
            gun = item;
            holder = child;
            return true;
        });
        return false;
    });
    return holder;
}

struct TypeSlot {
    WeaponSlot slot;
    uint32_t unknown[2];
};

struct TypePlace {
    WeaponSlot slot;
    uint32_t unknown;
};

/* The slots of a gun. */
class GunSlots {
  public:
    explicit GunSlots(uintptr_t type) {
        const auto info = memory::read<ItemType>(type);
        for (uint32_t i = 0; i < info.slotCount && i < mostSlots; i++) {
            slots_[size_++] = memory::read<TypeSlot>(info.slots + (i * sizeof(TypeSlot))).slot;
        }
    }

    [[nodiscard]] List<const WeaponSlot> all() const { return {slots_, size_}; }

    /* Adds an item once for every slot that it goes in. */
    void addFitting(const CatalogItem &item, PartWriter &parts) const {
        const auto info = memory::read<ItemType>(item.type);
        for (uint32_t i = 0; i < info.placeCount && i < mostSlots; i++) {
            const auto place = memory::read<TypePlace>(info.places + (i * sizeof(TypePlace)));
            if (contains(all(), place.slot)) {
                parts.add(read(item, place.slot));
            }
        }
    }

  private:
    WeaponSlot slots_[mostSlots] = {};
    int32_t size_ = 0;
};

} // namespace

const char *nameOf(const WeaponPart &part) {
    return gameText(itemTextKey(part.id, ItemText::Name));
}

const char *finishOf(const WeaponPart &part) {
    return gameText(itemTextKey(part.id, ItemText::Finish));
}

uint32_t colorOf(const WeaponPart &part) {
    const bool isLook = contains(lookSlots, part.slot);
    return isLook ? swatchOf(part.id) : noColor;
}

int32_t roundsIn(const WeaponPart &part) {
    constexpr uintptr_t statisticCount = 0x14;
    constexpr uintptr_t statisticList = 0x18;
    const uintptr_t asset = AssetTable(addresses::weaponParts).find(part.id);
    const uintptr_t data = asset ? memory::readPointer(asset + offsetof(Asset, data)) : 0;
    return data ? Statistics(data + statisticCount, data + statisticList).get<int32_t>(Statistic::Rounds, 0) : 0;
}

Gun::operator bool() const {
    return holderOf(owner_, weapon_).info != 0;
}

WeaponPart Gun::partIn(WeaponSlot slot) const {
    WeaponPart room[mostPartsOnGun];
    for (const WeaponPart &part : parts(room)) {
        if (part.slot == slot) {
            return part;
        }
    }
    return {};
}

List<WeaponPart> Gun::parts(List<WeaponPart> room) const {
    PartWriter parts(room);
    const ItemCatalog catalog;
    visitChildren(holderOf(owner_, weapon_), [&](const OwnedItem &part) {
        parts.add(read(catalog.find(itemOf(part)), WeaponSlot{part.slot}));
        return false;
    });
    return parts.written();
}

List<WeaponPart> Gun::fittingParts(List<WeaponPart> room) const {
    PartWriter parts(room);
    const OwnedItem holder = holderOf(owner_, weapon_);
    if (holder.info == 0) {
        return {};
    }
    const ItemCatalog catalog;
    const GunSlots slots(catalog.find(itemOf(holder)).type);
    for (uint32_t i = 0; i < catalog.size() && !parts.isFull(); i++) {
        const CatalogItem item = catalog.at(i);
        if (item.group == ItemGroup::Attachment || item.group == ItemGroup::Look) {
            slots.addFitting(item, parts);
        }
    }
    return parts.written();
}

bool Gun::fit(List<const WeaponPart> parts) const {
    const OwnedItem holder = holderOf(owner_, weapon_);
    if (holder.info == 0) {
        return false;
    }
    InventoryChange change(owner_);
    for (const WeaponPart &part : parts) {
        const bool isThere = visitChildren(holder, [&](const OwnedItem &old) {
            if (WeaponSlot{old.slot} != part.slot) {
                return false;
            }
            if (itemOf(old) != part.id) {
                change.remove(old);
            }
            return itemOf(old) == part.id;
        });
        if (!isThere) {
            change.add(part.id, holder, static_cast<uint32_t>(part.slot));
        }
    }
    return change.commit();
}

bool Gun::takeOff(List<const WeaponSlot> slots) const {
    const OwnedItem holder = holderOf(owner_, weapon_);
    if (holder.info == 0) {
        return false;
    }
    InventoryChange change(owner_);
    visitChildren(holder, [&](const OwnedItem &part) {
        if (contains(slots, WeaponSlot{part.slot})) {
            change.remove(part);
        }
        return false;
    });
    return change.commit();
}

bool Gun::useParts() const {
    const InventoryData *all = Inventory(owner_).data();
    bool isAnyNew = false;
    visitChildren(holderOf(owner_, weapon_), [&](const OwnedItem &part) {
        if (!part.isInUse()) {
            setInUse(*all, part, true, InventoryChange::silent);
            isAnyNew = true;
        }
        return false;
    });
    return isAnyNew;
}

} // namespace ol
