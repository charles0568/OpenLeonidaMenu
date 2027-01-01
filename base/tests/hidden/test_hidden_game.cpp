#include "check.hpp"
#include "hidden_game.hpp"

#include <algorithm>
#include <array>
#include <memory>

using namespace ol;
using namespace ol::loader;

TEST(knowsEachVersionWithoutItsCode) {
    for (const Build &build : builds) {
        const HiddenGame hidden(build);
        CHECK(checkGame().state == GameState::Ready);
        for (const char *version : {"", "01.002.001", "01.003.001", "01.003.002"}) { /* a patch can say anything */
            fakeProcess.version = version;
            const GameCheck check = checkGame();
            CHECK(check.state == GameState::Ready);
            CHECK(check.game.build == &build);
        }
    }
}

TEST(waitsForTheDataOfAnUnknownVersion) {
    const HiddenGame hidden(builds[1]);
    fakeProcess.version = "01.003.002";
    for (const int32_t count : {0, 128}) {
        hidden.fillPointers(count);
        CHECK(checkGame().state == GameState::NotReady);
    }
    hidden.fillPointers(250); /* other tools replaced the rest */
    CHECK(checkGame().state == GameState::Ready);
}

TEST(goesByTheVersionNumberWhenTheDataDoesNotTell) {
    const HiddenGame hidden(builds[1]);
    hidden.fillPointers(0);
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::Ready);
    CHECK(check.game.build == &builds[1]);
}

TEST(refusesAnUpdateWhateverItsNumber) {
    const HiddenGame hidden(builds[1]);
    hidden.fillPointers(256, 16);
    CHECK(checkGame().state == GameState::Unsupported);
    fakeProcess.version = "01.004.000";
    CHECK(checkGame().state == GameState::Unsupported);
}

TEST(waitsUntilTheSlotsAreFilled) {
    const HiddenGame hidden(builds[0]);
    hidden.put(addresses::padSlot, hidden.game().address(addresses::padStub) + sizeof(ImportStub));
    CHECK(checkGame().state == GameState::NotReady);
    hidden.put(addresses::padSlot, HiddenGame::systemRoutine);
    CHECK(checkGame().state == GameState::Ready);
    hidden.put(addresses::imageSlot, 0);
    CHECK(checkGame().state == GameState::NotReady);
}

TEST(refusesAnotherVersion) {
    const HiddenGame hidden(builds[0]);
    hidden.put(addresses::soundSlot, hidden.game().address(addresses::imageRoutine));
    CHECK(checkGame().state == GameState::NotReady);
    hidden.put(addresses::soundSlot, HiddenGame::systemRoutine); /* of another tool */
    CHECK(checkGame().state == GameState::Ready);
    fakeProcess.memory[0].end += remote::pageSize;
    CHECK(checkGame().state == GameState::NotReady);
}

TEST(hooksTheDataAndNoCode) {
    const HiddenGame hidden(builds[0]);
    const auto trampolines = std::make_unique<Trampolines>();
    const LoadedCore core = coreWith(*trampolines);
    CHECK(installDataHooks(hidden.game(), core));
    for (const AddressId slot : slots) {
        CHECK(hidden.get(slot) >= core.trampolines && hidden.get(slot) < core.trampolines + trampolines->size());
    }
}

TEST(aHookThatFailsTakesTheOthersWithIt) {
    for (int failing = 1; failing <= static_cast<int>(slots.size()); failing++) {
        const HiddenGame hidden(builds[0]);
        std::array<uint64_t, slots.size()> before = {};
        std::ranges::transform(slots, before.begin(), [&](AddressId slot) { return hidden.get(slot); });
        const auto trampolines = std::make_unique<Trampolines>();
        fakeProcess.failingSlotWrite = failing;
        CHECK(!installDataHooks(hidden.game(), coreWith(*trampolines)));
        for (size_t i = 0; i < slots.size(); i++) {
            CHECK_EQUAL(hidden.get(slots[i]), before[i]);
        }
    }
}

TEST(hooksTheSameInAReadableGame) {
    const ReadableGame readable;
    const LoadedCore core = readable.core();
    CHECK(installHooks(readable.game(), core));
    for (const AddressId slot : slots) {
        CHECK(readable.get(slot) >= core.trampolines);
        CHECK(readable.get(slot) < core.trampolines + LoadedCore::trampolinesSize);
    }
}

TEST(noHooksWhenTheScriptsAreUnknown) {
    const ReadableGame readable;
    readable.put(addresses::scriptSlot, readable.game().address(addresses::imageRoutine));
    CHECK(!installHooks(readable.game(), readable.core()));
    CHECK_EQUAL(readable.get(addresses::imageSlot), readable.game().address(addresses::imageRoutine));
}
