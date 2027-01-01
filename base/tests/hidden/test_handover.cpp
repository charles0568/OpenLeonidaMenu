#include "check.hpp"
#include "hidden_game.hpp"

#include "ol_loader/handover.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <thread>

#include <unistd.h>

using namespace ol;
using namespace ol::loader;
using namespace std::chrono_literals;

namespace {

using Stage = LeaveBox::Stage;
using Turn = LoaderLock::Turn;

constexpr uint64_t otherTool = 0xA00005670;

/* What the game has in the slots that the menu changes. */
using Places = std::array<uint64_t, slots.size()>;

Places placesOf(const HiddenGame &game) {
    Places places = {};
    std::ranges::transform(slots, places.begin(), [&](AddressId slot) { return game.get(slot); });
    return places;
}

/* A loader whose menu is in a game, and another one that waits. The test acts for the core. */
class Reload {
  public:
    Reload(const HiddenGame &hidden, const LoadedCore &core, std::chrono::milliseconds patience = 5s)
        : path_(std::filesystem::temp_directory_path() / ("ol_handover_" + std::to_string(getpid()))),
          hooks_(*(hidden.game().process.hidesCode() ? installDataHooks(hidden.game(), core)
                                                     : installHooks(hidden.game(), core))) {
        std::filesystem::remove(path_);
        lock_.emplace(path_.c_str());
        lock_->waitForTurn();
        lock_->tellRunning({.game = 1, .trampolines = core.trampolines});
        handover_.emplace(*lock_, hidden.game().process, reinterpret_cast<uint64_t>(&box), hooks_, codeHooks_,
                          patience);
    }
    ~Reload() {
        if (newcomer_.joinable()) {
            lock_.reset();
            newcomer_.join();
        }
        std::filesystem::remove(path_);
    }
    Reload(const Reload &) = delete;
    Reload &operator=(const Reload &) = delete;

    void sendAnother() {
        newcomer_ = std::thread([this] { turn_ = LoaderLock(path_.c_str()).waitForTurn({.standstill = 0ms}); });
        while (!lock_->isAsked()) {
            std::this_thread::sleep_for(1ms);
        }
    }

    bool poll() { return handover_->poll(); }

    /* What the other loader got. */
    Turn finish(bool isRoomMade) {
        if (isRoomMade) {
            lock_->makeRoom();
        }
        newcomer_.join();
        return turn_;
    }

    void installCodeHook(uint64_t place, uint64_t room) {
        codeBox->requests[2] = {.place = place,
                                .routine = 0x1122334455667788,
                                .code = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57},
                                .codeSize = 6,
                                .state = CodeHookBox::State::Asked};
        std::copy_n(codeBox->requests[2].code, codeBox->requests[2].codeSize, reinterpret_cast<uint8_t *>(place));
        codeHooks_ = CodeHooks(Process(1), reinterpret_cast<uint64_t>(codeBox.get()), room);
        codeHooks_.poll();
        CHECK(codeBox->requests[2].state == CodeHookBox::State::Installed);
    }

    LeaveBox box = {};
    std::unique_ptr<CodeHookBox> codeBox = std::make_unique<CodeHookBox>();

  private:
    std::filesystem::path path_;
    Hooks hooks_;
    CodeHooks codeHooks_{Process(1), reinterpret_cast<uint64_t>(codeBox.get()), 0};
    std::optional<LoaderLock> lock_;
    std::optional<Handover> handover_;
    std::thread newcomer_;
    Turn turn_ = Turn::Free;
};

/* The core does what it is asked for. */
void leave(Reload &reload) {
    CHECK(!reload.poll());
    CHECK_EQUAL(reload.box.isAsked, 1);
    reload.box.stage = Stage::Leaving;
    CHECK(!reload.poll());
    reload.box.stage = Stage::Gone;
    CHECK(reload.poll());
}

} // namespace

TEST(aHiddenGameGetsAllOfItBack) {
    for (const Build &build : builds) {
        const HiddenGame hidden(build);
        const Places before = placesOf(hidden);
        const auto trampolines = std::make_unique<std::array<Trampolines, 2>>();
        const LoadedCore core = coreWith((*trampolines)[0]);
        Reload reload(hidden, core);
        CHECK(leadsToCore(hidden.game(), core.trampolines));
        CHECK(placesOf(hidden) != before);
        reload.sendAnother();
        leave(reload);
        CHECK(placesOf(hidden) == before);
        CHECK(!leadsToCore(hidden.game(), core.trampolines));
        CHECK(reload.finish(true) == Turn::MadeRoom);

        const LoadedCore next = coreWith((*trampolines)[1]);
        const std::optional<Hooks> hooks = installDataHooks(hidden.game(), next);
        CHECK(hooks.has_value());
        CHECK(leadsToCore(hidden.game(), next.trampolines));
        CHECK(!leadsToCore(hidden.game(), core.trampolines));
    }
}

TEST(aReadableGameGetsAllOfItBack) {
    for (const Build &build : builds) {
        const ReadableGame readable(build);
        const Places before = placesOf(readable);
        Reload reload(readable, readable.core());
        CHECK(placesOf(readable) != before);
        reload.sendAnother();
        leave(reload);
        CHECK(placesOf(readable) == before);
        CHECK(reload.finish(true) == Turn::MadeRoom);
    }
}

TEST(aSlotThatAnotherToolTookStays) {
    for (const Build &build : builds) {
        const HiddenGame hidden(build);
        Places expected = placesOf(hidden);
        const auto trampolines = std::make_unique<Trampolines>();
        Reload reload(hidden, coreWith(*trampolines));
        hidden.put(addresses::padSlot, otherTool);
        *std::ranges::find(expected, HiddenGame::systemRoutine) = otherTool;
        reload.sendAnother();
        leave(reload);
        CHECK(placesOf(hidden) == expected);
        CHECK(reload.finish(true) == Turn::MadeRoom);
    }
}

TEST(theScriptsThatAnotherToolTookStayInAReadableGame) {
    const ReadableGame readable;
    Places expected = placesOf(readable);
    Reload reload(readable, readable.core());
    readable.put(addresses::scriptSlot, otherTool);
    *std::ranges::find(expected, readable.game().address(addresses::scriptRoutine)) = otherTool;
    reload.sendAnother();
    leave(reload);
    CHECK(placesOf(readable) == expected);
    CHECK(reload.finish(true) == Turn::MadeRoom);
}

TEST(theMenuStaysWhenItsCoreDoesNotAnswer) {
    const HiddenGame hidden(builds[0]);
    const auto trampolines = std::make_unique<Trampolines>();
    Reload reload(hidden, coreWith(*trampolines), 20ms);
    const Places before = placesOf(hidden);
    reload.sendAnother();
    CHECK(!reload.poll());
    CHECK_EQUAL(reload.box.isAsked, 1);
    std::this_thread::sleep_for(30ms);
    CHECK(!reload.poll());
    CHECK_EQUAL(reload.box.isAsked, 0);
    CHECK(reload.finish(false) == Turn::NotNow);
    CHECK(placesOf(hidden) == before);
    CHECK(!reload.poll());
    CHECK_EQUAL(reload.box.isAsked, 0);
}

TEST(aCoreThatBeganToLeaveIsWaitedFor) {
    const HiddenGame hidden(builds[0]);
    const auto trampolines = std::make_unique<Trampolines>();
    Reload reload(hidden, coreWith(*trampolines), 20ms);
    reload.sendAnother();
    reload.poll();
    reload.box.stage = Stage::Leaving;
    std::this_thread::sleep_for(30ms);
    for (int32_t i = 0; i < 3; i++) {
        CHECK(!reload.poll());
    }
    CHECK_EQUAL(reload.box.isAsked, 1);
    reload.box.stage = Stage::Gone;
    CHECK(reload.poll());
    CHECK(reload.finish(true) == Turn::MadeRoom);
}

TEST(aCoreThatNoticesInTimeStays) {
    const HiddenGame hidden(builds[0]);
    const auto trampolines = std::make_unique<Trampolines>();
    Reload reload(hidden, coreWith(*trampolines));
    const Places before = placesOf(hidden);
    reload.sendAnother();
    reload.poll();
    reload.box.stage = Stage::Leaving;
    reload.poll();
    reload.box.stage = Stage::Here;
    CHECK(!reload.poll());
    CHECK(reload.finish(false) == Turn::NotNow);
    CHECK(placesOf(hidden) == before);
}

TEST(theCodeOfTheGameComesBackToo) {
    const ReadableGame readable;
    Reload reload(readable, readable.core());
    const uint64_t place = readable.game().address(addresses::scriptRoutine) + 0x1000;
    const auto *const code = reinterpret_cast<const uint8_t *>(place);
    reload.installCodeHook(place, readable.core().trampolines + LoadedCore::trampolinesSize);
    CHECK_EQUAL(code[0], 0xe9);
    reload.sendAnother();
    leave(reload);
    CHECK(std::equal(code, code + 6, reload.codeBox->requests[2].code));
    CHECK(reload.finish(true) == Turn::MadeRoom);
}

TEST(theMenuStaysWhenAnotherToolChangedTheSameCode) {
    const ReadableGame readable;
    Reload reload(readable, readable.core());
    const uint64_t place = readable.game().address(addresses::scriptRoutine) + 0x1000;
    reload.installCodeHook(place, readable.core().trampolines + LoadedCore::trampolinesSize);
    const JumpCode others = encodeJump(place, place + 0x2000);
    std::ranges::copy(others, reinterpret_cast<uint8_t *>(place));
    reload.sendAnother();
    CHECK(!reload.poll());
    CHECK_EQUAL(reload.box.isAsked, 0);
    CHECK(reload.finish(false) == Turn::CodeChanged);
    CHECK(std::ranges::equal(others, std::span(reinterpret_cast<const uint8_t *>(place), others.size())));
}
