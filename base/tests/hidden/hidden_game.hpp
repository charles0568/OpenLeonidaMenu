#pragma once

#include "fake_process.hpp"

#include "ol_loader/inject.hpp"

#include <algorithm>
#include <array>

#include <sys/mman.h>

/* Games with the real offsets, to load the menu into. */

namespace ol::loader {

enum class Code : uint8_t { Hidden, Readable };

/* A game of one of the supported versions. Reading code that it hides ends the test. */
class HiddenGame {
  public:
    static constexpr uint64_t systemRoutine = 0x900001230;

    explicit HiddenGame(const Build &build, Code code = Code::Hidden)
        : image_(mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0)) {
        constexpr int runnable = 4;
        const auto base = reinterpret_cast<uint64_t>(image_);
        const uint64_t codeSize = remote::wholePages(build.entry(addresses::codeEnd.index, base) - base);
        if (code == Code::Hidden) {
            mprotect(image_, codeSize, PROT_NONE);
        }
        fakeProcess = {
            .memory = {{base, base + codeSize, runnable}, {base + codeSize, base + size, PROT_READ | PROT_WRITE}},
            .title = build.titleIds[0],
            .version = build.version,
            .base = base,
            .hidesCode = code == Code::Hidden};
        game_ = {.process = Process(1), .title = build.titleIds[0], .build = &build, .base = base};
        game_.process.lookAtCode();
        fillPointers(build.pointers.size());
        put(addresses::acquireSlot, game_.address(addresses::acquireRoutine));
        put(addresses::scriptSlot, game_.address(addresses::scriptRoutine));
        put(addresses::imageSlot, game_.address(addresses::imageRoutine));
        put(addresses::soundSlot, game_.address(addresses::soundRoutine));
        put(addresses::padSlot, systemRoutine);
    }
    ~HiddenGame() { munmap(image_, size); }
    HiddenGame(const HiddenGame &) = delete;
    HiddenGame &operator=(const HiddenGame &) = delete;

    [[nodiscard]] const Game &game() const { return game_; }
    [[nodiscard]] uint64_t get(AddressId slot) const { return *at(slot); }
    void put(AddressId slot, uint64_t routine) const { *at(slot) = routine; }

    /* The first of those that tell the version, `moved` by some bytes; the others are empty. Where another version has
     * them there is some other function, as in the real game. */
    void fillPointers(int32_t count, uint64_t moved = 0) const {
        const Build &build = *game_.build;
        for (const Build &other : builds) {
            for (const KnownPointer &pointer : other.pointers) {
                *reinterpret_cast<uint64_t *>(game_.base + (pointer.place - other.imageBase)) = game_.base;
            }
        }
        for (int32_t i = 0; i < build.pointers.size(); i++) {
            const KnownPointer &pointer = build.pointers.begin()[i];
            const uint64_t target = game_.base + (pointer.target - build.imageBase) + moved;
            *reinterpret_cast<uint64_t *>(game_.base + (pointer.place - build.imageBase)) = i < count ? target : 0;
        }
    }

  private:
    static constexpr size_t size = 0xe880000;

    [[nodiscard]] uint64_t *at(AddressId slot) const { return reinterpret_cast<uint64_t *>(game_.address(slot)); }

    void *image_;
    Game game_;
};

inline constexpr std::array slots = {addresses::acquireSlot, addresses::imageSlot, addresses::soundSlot,
                                     addresses::padSlot, addresses::scriptSlot};

using Trampolines = std::array<uint8_t, LoadedCore::trampolinesSize>;

inline LoadedCore coreWith(Trampolines &trampolines) {
    return {.trampolines = reinterpret_cast<uint64_t>(trampolines.data()),
            .codeHooks = 0,
            .shared = 0,
            .tick = 1,
            .pad = 2,
            .externalPad = 2,
            .render = 4,
            .image = 5,
            .sound = 6,
            .codeSize = remote::pageSize};
}

inline constexpr std::array calls = {addresses::frameHook, addresses::secondFrameHook};

/* A game whose code can be read, with the two calls that give the frames. */
class ReadableGame : public HiddenGame {
  public:
    explicit ReadableGame(const Build &build = builds[0]) : HiddenGame(build, Code::Readable) {
        for (const AddressId call : calls) {
            const uint64_t address = game().address(call);
            putCode(call, encodeCall(address, game().address(addresses::lockAcquire)));
        }
    }

    void putCode(AddressId place, const CallCode &code) const { codeAt(place) = code; }
    [[nodiscard]] CallCode &codeAt(AddressId place) const {
        return *reinterpret_cast<CallCode *>(game().address(place));
    }

    /* Close enough for a call: the zeros after the code. */
    [[nodiscard]] LoadedCore core() const {
        auto *const room = reinterpret_cast<Trampolines *>(game().address(addresses::codeEnd));
        return coreWith(*room);
    }
};

} // namespace ol::loader
