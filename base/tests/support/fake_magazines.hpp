#pragma once

#include "game.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <vector>

namespace ol::test {

/* A list of numbers like the game's. */
class FakeStatistics {
  public:
    void add(Statistic statistic, auto number) {
        Entry &entry = entries_.emplace_back(Entry{.unknown1 = 0, .statistic = statistic, .unknown2 = {}, .number = 0});
        static_assert(sizeof number == sizeof entry.number);
        std::memcpy(&entry.number, &number, sizeof number);
        list_.push_back(&entry);
    }

    [[nodiscard]] uint32_t count() const { return static_cast<uint32_t>(list_.size()); }
    [[nodiscard]] const void *list() const { return list_.data(); }

  private:
    struct Entry {
        uint64_t unknown1;
        Statistic statistic;
        uint32_t unknown2[5];
        uint32_t number;
    };

    static_assert(offsetof(Entry, statistic) == 0x8 && offsetof(Entry, number) == 0x20);

    std::deque<Entry> entries_;
    std::vector<const void *> list_;
};

/*
 * The table with the parts of guns, of which only magazines hold rounds:
 *
 *     const FakeMagazines magazines({{.id = Short, .rounds = 17}, {.id = Sight}});
 */
class FakeMagazines {
  public:
    struct Magazine {
        uint32_t id = 0;
        int32_t rounds = 0;
    };

    FakeMagazines(std::initializer_list<Magazine> magazines) {
        std::vector<Magazine> sorted = magazines;
        std::ranges::sort(sorted, {}, &Magazine::id);
        parts_.reserve(sorted.size());
        for (const Magazine &magazine : sorted) {
            FakeStatistics &numbers = numbers_.emplace_back();
            numbers.add(Statistic::Weight, 1.0F);
            if (magazine.rounds > 0) {
                numbers.add(Statistic::Rounds, magazine.rounds);
            }
            const Data &data = data_.emplace_back(
                Data{.unknown = {}, .statisticCount = numbers.count(), .statistics = numbers.list()});
            parts_.push_back({.unknown1 = {}, .data = &data, .unknown2 = 0, .id = magazine.id});
            /* The game counts places in bytes from the start of its memory, and 0 is none. */
            places_.push_back(static_cast<uint32_t>(parts_.size() * sizeof(Part)));
        }
        memory_ = reinterpret_cast<uintptr_t>(parts_.data()) - sizeof(Part);
        table_ = {.unknown = {}, .count = static_cast<uint32_t>(places_.size()), .places = places_.data()};
        test::put(addresses::weaponParts, &tablePointer_);
        test::put(addresses::assetMemory, &memory_);
    }

    FakeMagazines(const FakeMagazines &) = delete;
    FakeMagazines &operator=(const FakeMagazines &) = delete;

  private:
    struct Data {
        uint8_t unknown[0x14];
        uint32_t statisticCount;
        const void *statistics;
    };

    struct Part {
        uint8_t unknown1[0x10];
        const Data *data;
        uint32_t unknown2;
        uint32_t id;
    };

    struct Table {
        uint8_t unknown[0x14];
        uint32_t count;
        const uint32_t *places;
    };

    static_assert(offsetof(Data, statistics) == 0x18 && offsetof(Part, id) == 0x1c);

    std::deque<FakeStatistics> numbers_;
    std::deque<Data> data_;
    std::vector<Part> parts_;
    std::vector<uint32_t> places_;
    Table table_ = {};
    const Table *tablePointer_ = &table_;
    uintptr_t memory_ = 0;
};

} // namespace ol::test
