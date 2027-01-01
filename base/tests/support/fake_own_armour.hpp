#pragma once

#include "fake_natives.hpp"
#include "game.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <list>
#include <vector>

namespace ol::test {

/*
 * The wardrobe that a character has in the inventory of the game, next to a FakeWardrobe that has the pieces:
 *
 *     FakeOwnArmour own(FakeOwnArmour::man);
 *     own.add(Plates);
 */
class FakeOwnArmour {
  public:
    static constexpr uint32_t woman = textKeyOf("slotid_character_0");
    static constexpr uint32_t man = textKeyOf("slotid_character_1");
    static constexpr uint32_t armourSlot = textKeyOf("slotid_wardrobe_armor_torso");
    static constexpr uint32_t bodyArmourTag = 0x1868c65d;

    explicit FakeOwnArmour(uint32_t character) {
        current_ = this;
        bag_.owner = inventoryId;
        bag_.character = character;
        wardrobe_.info = info_;
        connect();
        const InventoryData *bag = &bag_;
        const uint32_t number = 5;
        std::memcpy(component_ + 0x18, &bag, sizeof bag);
        std::memcpy(fake::playerObject + 0x9c, &number, sizeof number);
        test::put(values::entityId, 0x9c);
        test::put(addresses::noRequest, &refusedRequest_);
        test::put(addresses::inventoryOf, +[](uint32_t) { return reinterpret_cast<uintptr_t>(current_->component_); });
        test::put(natives::inventoryChangeBegin, +[](NativeContext *context) { context->result[0].i = change; });
        test::put(natives::inventoryChangeAdd, addition);
        test::put(natives::inventoryChangeCommit, +[](NativeContext *context) { context->result[0].i = 1; });
        test::put(natives::inventoryUseItem, use);
    }

    FakeOwnArmour(const FakeOwnArmour &) = delete;
    FakeOwnArmour &operator=(const FakeOwnArmour &) = delete;

    void add(uint32_t piece, uint32_t slot = armourSlot) {
        const uint64_t id = (uint64_t{owned_.size() + 1} << 32U) | 1U;
        owned_.push_back({.id = {id, 0xabcd}, .info = {0, 0, piece, 0}, .slot = slot});
        connect();
    }

    [[nodiscard]] std::vector<uint32_t> pieces() const {
        std::vector<uint32_t> ids;
        std::ranges::transform(owned_, std::back_inserter(ids), [](const Owned &item) { return item.info[2]; });
        return ids;
    }

    /* Those that the game takes for worn. */
    [[nodiscard]] std::vector<uint32_t> worn() const {
        std::vector<uint32_t> ids;
        for (const Owned &item : owned_) {
            if (item.isInUse) {
                ids.push_back(item.info[2]);
            }
        }
        return ids;
    }

  private:
    static constexpr uint32_t inventoryId = 0xc0000003;
    static constexpr int32_t change = 3;

    /* As the game has it. */
    struct Item {
        uint64_t unknown1;
        const Item *const *children;
        uint64_t childCount;
        uint64_t amount;
        uint64_t id[2];
        uint64_t unknown2;
        const uint32_t *info; /* the third number is the id of the item */
        uint32_t slot;
        uint32_t state;
        uint64_t unknown3[2];
    };

    struct Owned {
        uint64_t id[2];
        uint32_t info[4];
        uint32_t slot;
        bool isInUse = false;
        Item item = {};
    };

    void connect() {
        constexpr uint32_t inUse = 0x41;
        constexpr uint32_t notInUse = 0x40;
        children_.clear();
        for (Owned &owned : owned_) {
            owned.item = {.id = {owned.id[0], owned.id[1]},
                          .info = owned.info,
                          .slot = owned.slot,
                          .state = owned.isInUse ? inUse : notInUse};
            children_.push_back(&owned.item);
        }
        wardrobe_.children = children_.data();
        wardrobe_.childCount = children_.size();
        bag_.holders[4] = reinterpret_cast<uintptr_t>(&wardrobe_);
    }

    static uint32_t numberAt(const void *data, size_t place) {
        uint32_t value = 0;
        std::memcpy(&value, static_cast<const uint8_t *>(data) + place, sizeof value);
        return value;
    }

    static void addition(NativeContext *context) {
        const void *what = context->args[1].p;
        current_->add(numberAt(what, 0x24), numberAt(what, 0x3c));
    }

    static void use(NativeContext *context) {
        for (Owned &owned : current_->owned_) {
            if (owned.id[0] >> 32U == numberAt(context->args[1].p, 0)) {
                owned.isInUse = context->args[2].u != 0;
            }
        }
        current_->connect();
    }

    static inline FakeOwnArmour *current_ = nullptr;

    std::list<Owned> owned_;
    std::vector<const Item *> children_;
    const uint32_t info_[4] = {0, 0, textKeyOf("wardrobe"), 0};
    uint32_t refusedRequest_ = 9;
    Item wardrobe_ = {};
    InventoryData bag_ = {};
    alignas(8) uint8_t component_[0x20] = {};
};

} // namespace ol::test
