#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "ol_loader/game.hpp"
#include "ol_loader/shared_memory.hpp"

/* The steps that put the core into the game, in order. Each logs what it did or what went wrong. There is another way
 * for a game that hides its code. */

namespace ol::loader {

/*
 * Lets the game have the shared memory, close enough to its code for a call, and returns where. A small stub in unused
 * code space makes the game's own thread open it, in one of its frames; everything is restored afterwards. A game that
 * hides its code needs remote::map instead.
 */
std::optional<uint64_t> mapNearCode(const Game &game, const SharedMemory &memory);

/* A free place of this size for it, or nothing when all are taken. */
std::optional<uint64_t> choosePlace(const Game &game, size_t size);

/* Where the parts of the core are in the game. */
struct LoadedCore {
    static constexpr size_t trampolinesSize = 0x400;

    uint64_t trampolines; /* room for them */
    uint64_t codeHooks;   /* and for those of CodeHooks */
    uint64_t shared;      /* the SharedBlock */
    uint64_t tick;        /* the functions for the hooks */
    uint64_t pad;
    uint64_t externalPad;
    uint64_t render;
    uint64_t image;
    uint64_t sound;
    size_t codeSize; /* from the trampolines on, everything that is code */
};

/* Whether loadCore would find a place in the game. The menus that were loaded before keep theirs. */
bool hasRoomForCore(const Game &game);

/* Puts the core, its host table and the images in shared memory, and lets the game have it. In a game that hides its
 * code, the core cannot be run yet. */
std::optional<LoadedCore> loadCore(Game &game);

/* One place in the game to change. */
struct Patch {
    const char *name;
    uint64_t address;
    std::vector<uint8_t> before;
    std::vector<uint8_t> after;
};

/* What leads the game to the core. */
class Hooks {
  public:
    Hooks(const Process &process, std::vector<Patch> patches) : process_(process), patches_(std::move(patches)) {}

    /*
     * Gives the game back what it had there, once the core has let go. A place that another tool has changed since
     * stays as it is. That tool still calls the core, which does nothing any more, and goes on to what was there
     * before.
     */
    void remove() const;

  private:
    [[nodiscard]] bool takeBack(const Patch &patch) const;

    Process process_;
    std::vector<Patch> patches_;
};

/* Points the game's frame, controller, render, image and sound calls at the core. If one fails, those
 * already in place are undone. */
std::optional<Hooks> installHooks(const Game &game, const LoadedCore &core);

/* The same for a game that hides its code. Lets the core run, and changes only addresses in the game's data. Its
 * scripts give the frames. */
std::optional<Hooks> installDataHooks(const Game &game, const LoadedCore &core);

/* Whether the game still reads the controller through the menu. Another tool may have changed that. */
bool isPadHookInPlace(const Game &game, const LoadedCore &core);

/* Whether the game still calls the core that has its trampolines there. */
bool leadsToCore(const Game &game, uint64_t trampolines);

} // namespace ol::loader
