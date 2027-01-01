#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>

#include <sys/types.h>

namespace ol::loader {

/* How long a loader waits for the one that is there already. */
struct LoaderPatience {
    std::chrono::milliseconds starting{5'000};     /* for a loader without a menu in the game to leave */
    std::chrono::milliseconds answer{15'000};      /* for one with a menu to say something */
    std::chrono::milliseconds standstill{600'000}; /* for the game to go on, as a menu can't leave before */
};

/*
 * Lets one loader work at a time, and lets a newer one ask it to make room. Both use the same file. The lock on it goes
 * away with the process that holds it, however that ends. In the file, the holder tells how far it is, and another
 * loader writes that it waits.
 */
class LoaderLock {
  public:
    enum class State : uint32_t {
        Unknown, /* a loader up to 0.6.1 leaves the file empty */
        Starting,
        Running, /* its menu is in the game */
        Leaving, /* it makes room, and does not change its mind any more */
        Left,    /* nothing in the game uses its menu */
    };

    enum class Refusal : uint32_t { None, NotNow, CodeChanged };

    /* The game that has a menu, and where. */
    struct Place {
        int32_t game = 0;
        uint64_t trampolines = 0;
    };

    enum class Turn : uint8_t {
        Free,        /* no other loader was there */
        MadeRoom,    /* the other one did */
        TooOld,      /* the other one does not know how to */
        Starting,    /* it has no menu in the game yet, and does not know how to leave then */
        NotNow,      /* its menu could not leave, and goes on */
        CodeChanged, /* the same, because another tool changed what it would have to give back */
        NoRoom,      /* one more menu does not fit into the game, so nobody was asked */
        Overtaken,   /* a newer one waits now */
    };

    using Patience = LoaderPatience;

    explicit LoaderLock(const char *path);
    ~LoaderLock();
    LoaderLock(const LoaderLock &) = delete;
    LoaderLock &operator=(const LoaderLock &) = delete;

    /* --- Before this loader has the lock --- */

    /* Returns with the lock when it is Free or MadeRoom. A menu that is in the game is only asked to leave when
     * `hasRoom` says that the next one fits. */
    Turn waitForTurn(const Patience &patience = {}, const std::function<bool()> &hasRoom = {});

    /* --- With the lock --- */

    /* Of the last menu that was loaded and not taken out again. Its game may be gone. */
    [[nodiscard]] const Place &lastMenu() const { return own_.place; }

    void tellRunning(const Place &place);

    /* Whether another loader waits. */
    [[nodiscard]] bool isAsked() const;
    void refuse(Refusal reason); /* the menu goes on */
    void tellLeaving();

    /* Lets the next loader have the lock, now that the game does not use this menu any more. */
    void makeRoom();

  private:
    /* Loaders of other versions read it too, so it can only grow at its end. */
    struct Record {
        static constexpr uint32_t expectedMagic = 0x4B434C4F; /* "OLCK" */

        uint32_t magic = expectedMagic;
        State state = State::Unknown;
        Place place;
        uint32_t refused = 0; /* the number of the last request that was refused */
        Refusal refusal = Refusal::None;
    };
    static_assert(sizeof(Record) == 0x20);

    /* The number of a request, by the loader that waits. 0 for none. */
    static constexpr off_t askedAt = 0x100;

    /* Which loader came last. The ones before it do not wait any more. */
    static constexpr off_t newestAt = 0x104;

    [[nodiscard]] bool take();
    [[nodiscard]] Record read() const;
    [[nodiscard]] Record readOther() const;
    [[nodiscard]] uint32_t readNumber(off_t place) const;
    void writeNumber(off_t place, uint32_t number) const;
    [[nodiscard]] uint32_t asked() const { return readNumber(askedAt); }
    void ask(uint32_t number) const { writeNumber(askedAt, number); }
    void tell(State state);
    void write() const;
    void release();

    int file_;
    bool isHeld_ = false;
    Record own_;
};

} // namespace ol::loader
