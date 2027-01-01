#include "check.hpp"
#include "core/teleport.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

/* A teleport with something behind the vehicle. */

using namespace ol;

namespace {

constexpr int32_t lorry = 0;
constexpr int32_t trailer = 1;
constexpr int32_t parked = 2;

template <typename T> void set(uint8_t *data, size_t place, const T &value) {
    std::memcpy(data + place, &value, sizeof value);
}

/* Flat ground with a wall on it at most. The game hooks on at once, and lets go in one of its next frames. */
class FakeRig {
  public:
    using Vehicles = test::FakeEntities<3>;

    static constexpr float ground = 5.0F;
    static constexpr Vec3 start = {.x = 900.0F, .y = 900.0F, .z = ground};
    static constexpr Vec3 behind = {.y = -8.0F, .z = 0.5F}; /* the trailer, which is turned a bit */
    static constexpr float turn = 0.2F;

    static inline std::optional<float> wall; /* to the south of it, all is solid */
    static inline bool hasHitch;             /* that works */
    static inline int32_t framesToLetGo;
    static inline int32_t attached;
    static inline int32_t dropped;
    static inline bool isFrozen[3];
    static inline bool isAsleep[3]; /* and hangs in the air */
    static inline Vec3 velocity[3];

    static void use() {
        using test::put;
        test::start();
        wall.reset();
        hasHitch = true;
        framesToLetGo = 2;
        attached = 0;
        dropped = 0;
        std::memset(gear, 0, sizeof gear);
        std::memset(hitch, 0, sizeof hitch);
        std::memset(hook, 0, sizeof hook);
        std::memset(rope, 0, sizeof rope);
        std::ranges::fill(isFrozen, false);
        std::ranges::fill(isAsleep, false);
        std::ranges::fill(velocity, Vec3{});
        Vehicles::use(EntityKind::Vehicle);
        test::Recorded<natives::pedVehicle>::use();
        test::Recorded<natives::pedVehicle>::result = Vehicles::firstHandle;
        test::Recorded<natives::vehicleOnGround>::use();
        test::Recorded<natives::entitySpin>::use();
        put(values::entityArchetype, 0x20);
        put(values::entityRight, 0x40);
        put(values::entityForward, 0x50);
        put(values::entityPlace, placeField);
        put(values::entityId, idField);
        put(natives::entityPosition, answerPlace);
        put(natives::entitySetPosition, place);
        put(natives::entityMove, move);
        put(natives::entityRotate, rotate);
        put(natives::entityFreeze, freeze);
        put(natives::entityVelocity, answerVelocity);
        put(natives::entitySetVelocity, setVelocity);
        put(natives::entityWake, +[](NativeContext *context) { isAsleep[slotOf(context)] = false; });
        put(natives::surfaceHeight, answerSurface);
        put(natives::rayStart, startRay);
        put(natives::rayResult, answerRay);
        put(
            addresses::vehicleTowing,
            +[](uint32_t number) { return number == lorry + 1 ? reinterpret_cast<uintptr_t>(gear) : 0; });
        put(natives::vehicleHasTrailer, +[](NativeContext *context) { context->result[0].u = isHooked() ? 1 : 0; });
        put(natives::vehicleDetachTrailer, +[](NativeContext *) { isLettingGo = isHooked(); });
        put(natives::vehicleAttachTrailer, attach);
        put(
            natives::vehicleDropLoad, +[](NativeContext *) {
                dropped++;
                set(rope, loadField, uintptr_t{0});
            });
        set(gear, 0x121, uint8_t{5});
        set(gear, 0x88, static_cast<const uint8_t *>(hitch));
        set(gear, 0xd8, static_cast<const uint8_t *>(hook));
        isLettingGo = false;
        park(lorry, start, 0.0F);
        park(trailer, start + behind, turn);
        set(hitch, trailerField, Vehicles::object(trailer));
    }

    static void park(int32_t slot, const Vec3 &where, float heading) {
        Vehicles::set(slot, fake::kindField, EntityKind::Vehicle);
        Vehicles::set(slot, 0x20, reinterpret_cast<uintptr_t>(bounds));
        Vehicles::set(slot, idField, static_cast<uint32_t>(slot + 1));
        Vehicles::set(slot, placeField, where);
        face(slot, heading);
    }

    static void hangOnHook(int32_t slot) {
        set(hook, 0x1c4, uint32_t{1});
        set(hook, 0x1c8, static_cast<const uint8_t *>(rope));
        set(rope, loadField, Vehicles::object(slot));
    }

    static void unhook() { set(hitch, trailerField, uintptr_t{0}); }
    static bool isHooked() { return trailerObject() != 0; }

    /* Lets the game do its part of each frame. */
    static void frames(int32_t count) {
        for (int32_t i = 0; i < count; i++) {
            /* One that is frozen does nothing, and a trailer that stays on may not come off. */
            if (isLettingGo && !isFrozen[lorry] && stays() == 0 && --framesToLetGo <= 0) {
                unhook();
                isLettingGo = false;
            }
            if (isHooked() && (placeOf(trailer) - placeOf(lorry)).length() > 20.0F) {
                hung = true;
            }
            test::frame();
        }
    }

    static Vec3 placeOf(int32_t slot) { return read(slot, placeField); }
    static Vec3 forwardOf(int32_t slot) { return read(slot, 0x50); }

    static uint8_t stays() { return hitch[Towing::trailerStays]; }
    static void setStays(uint8_t value) { hitch[Towing::trailerStays] = value; }

    /* Whether the trailer is behind the lorry like at the start. */
    static bool isBehind() {
        return (placeOf(trailer) - placeOf(lorry) - behind).length() < 0.01F &&
               std::abs(forwardOf(trailer).x + std::sin(turn)) < 0.001F;
    }

    static inline bool hung; /* on each other from far away */

  private:
    static constexpr size_t placeField = 0x70;
    static constexpr size_t idField = 0x9c;
    static constexpr size_t trailerField = 0x108;
    static constexpr size_t loadField = 0xd8;

    static uintptr_t trailerObject() {
        uintptr_t object = 0;
        std::memcpy(&object, hitch + trailerField, sizeof object);
        return object;
    }

    static Vec3 read(int32_t slot, size_t field) {
        Vec3 value;
        std::memcpy(&value, reinterpret_cast<const void *>(Vehicles::object(slot) + field), sizeof value);
        return value;
    }

    static int32_t slotOf(const NativeContext *context) {
        return static_cast<int32_t>(context->args[0].u - Vehicles::firstHandle);
    }

    static Vec3 vectorIn(const NativeContext *context, size_t argument) {
        Vec3 value;
        std::memcpy(&value, &context->args[argument], sizeof value);
        return value;
    }

    static void face(int32_t slot, float heading) {
        const Vec3 forward = {.x = -std::sin(heading), .y = std::cos(heading)};
        Vehicles::set(slot, 0x40, Vec3{.x = forward.y, .y = -forward.x});
        Vehicles::set(slot, 0x50, forward);
    }

    static void answerPlace(NativeContext *context) {
        const bool isPlayer = context->args[0].u == fake::player.lo;
        const Vec3 where = placeOf(isPlayer ? lorry : slotOf(context));
        std::memcpy(context->result, &where, sizeof where);
    }

    static void place(NativeContext *context) {
        Vehicles::set(slotOf(context), placeField, vectorIn(context, 2));
        face(slotOf(context), context->args[4].f);
    }

    static void move(NativeContext *context) { Vehicles::set(slotOf(context), placeField, vectorIn(context, 2)); }
    static void rotate(NativeContext *context) { face(slotOf(context), vectorIn(context, 2).z); }
    static void freeze(NativeContext *context) { isFrozen[slotOf(context)] = context->args[2].u != 0; }

    static void answerVelocity(NativeContext *context) {
        std::memcpy(context->result, &velocity[slotOf(context)], sizeof(Vec3));
    }

    static void setVelocity(NativeContext *context) {
        const int32_t slot = slotOf(context);
        velocity[slot] = vectorIn(context, 2);
        isAsleep[slot] = isAsleep[slot] || velocity[slot].length() == 0.0F;
    }

    static void attach(NativeContext *context) {
        attached++;
        if (hasHitch && !isHooked()) {
            set(hitch, trailerField,
                Vehicles::object(static_cast<int32_t>(context->args[2].u - Vehicles::firstHandle)));
            setStays(1);
        }
    }

    static void answerSurface(NativeContext *context) {
        std::memcpy(context->args[3].p, &ground, sizeof ground);
        context->result[0].u = 1;
    }

    static void startRay(NativeContext *context) {
        from = vectorIn(context, 0);
        to = vectorIn(context, 2);
        context->result[0].i = 1;
    }

    static void answerRay(NativeContext *context) {
        float nearest = 2.0F;
        if (from.z >= ground && to.z < ground) {
            nearest = (from.z - ground) / (from.z - to.z);
        }
        if (wall && from.y > *wall && to.y < *wall) {
            nearest = std::min(nearest, (from.y - *wall) / (from.y - to.y));
        }
        const bool isHit = nearest <= 1.0F;
        *static_cast<int32_t *>(context->args[1].p) = isHit ? 1 : 0;
        *static_cast<Vec3 *>(context->args[2].p) = isHit ? from + ((to - from) * nearest) : to;
        context->result[0].i = 2;
    }

    alignas(8) static inline uint8_t gear[0x130];
    alignas(8) static inline uint8_t hitch[0x200];
    alignas(8) static inline uint8_t hook[0x200];
    alignas(8) static inline uint8_t rope[0x280];
    static inline bool isLettingGo;
    static inline Vec3 from;
    static inline Vec3 to;
    /* A model of 2 by 5 metres, 2 metres high, with its place at the bottom. */
    alignas(8) static inline const
        float bounds[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1.0F, -2.5F, 0, 0, 1.0F, 2.5F, 2.0F, 0};
};

constexpr Vec3 far = {.x = 100.0F, .y = -200.0F, .z = FakeRig::ground};

void go(const Vec3 &target, Arrival arrival = Arrival::Exact) {
    FakeRig::hung = false;
    CHECK(Player::teleport(target, arrival));
    FakeRig::frames(100);
    CHECK(!Player::isTeleporting());
    CHECK((FakeRig::placeOf(lorry) - target).horizontalLength() < 0.01F);
    CHECK(!FakeRig::isFrozen[lorry]);
    CHECK(!FakeRig::isFrozen[trailer]);
    CHECK(!FakeRig::hung);
}

} // namespace

TEST(aTrailerComesAlong) {
    for (const Arrival arrival : {Arrival::Exact, Arrival::Nearby, Arrival::Ground}) {
        FakeRig::use();
        go(far, arrival);
        CHECK(FakeRig::isBehind());
        CHECK(FakeRig::isHooked());
    }
}

TEST(aTrailerComesAlongIntoTheAirAndBack) {
    FakeRig::use();
    go(FakeRig::start + Vec3{.z = 200.0F});
    CHECK(FakeRig::isBehind());
    CHECK(FakeRig::isHooked());
    FakeRig::framesToLetGo = 2;
    CHECK(Player::teleportBack());
    FakeRig::frames(100);
    CHECK(FakeRig::placeOf(lorry).distance(FakeRig::start) < 0.01F);
    CHECK(FakeRig::isBehind());
    CHECK(FakeRig::isHooked());
}

TEST(aTrailerTurnsWithItsLorry) {
    FakeRig::use();
    FakeRig::park(lorry, FakeRig::start, 1.5707964F); /* to the west, and the trailer to its south */
    go(far);
    CHECK(FakeRig::isBehind());
}

TEST(aLorryWithoutATrailerLeavesAtOnce) {
    FakeRig::use();
    FakeRig::unhook();
    CHECK(Player::teleport(far));
    CHECK(FakeRig::isFrozen[lorry]);
    FakeRig::frames(30);
    CHECK(!Player::isTeleporting());
    CHECK_EQUAL(FakeRig::attached, 0);
    CHECK(FakeRig::placeOf(trailer).distance(FakeRig::start + FakeRig::behind) < 0.01F);
}

TEST(aTrailerWithoutRoomStaysBehindAndLoose) {
    FakeRig::use();
    FakeRig::wall = far.y - 4.0F;
    go(far);
    CHECK(!FakeRig::isHooked());
    CHECK_EQUAL(FakeRig::attached, 0);
    CHECK(FakeRig::placeOf(trailer).distance(FakeRig::start + FakeRig::behind) < 0.01F);

    FakeRig::use();
    FakeRig::park(parked, far + FakeRig::behind, 0.0F);
    go(far);
    CHECK(!FakeRig::isHooked());
}

TEST(aTrailerThatDoesNotFitOnAgainIsLeftAlone) {
    FakeRig::use();
    FakeRig::hasHitch = false;
    go(far);
    CHECK(!FakeRig::isHooked());
    CHECK(FakeRig::isBehind());
    const int32_t tries = FakeRig::attached;
    CHECK(tries > 1);
    FakeRig::frames(50);
    CHECK_EQUAL(FakeRig::attached, tries);
}

TEST(aTrailerThatIsNotLetGoStillComesAlong) {
    FakeRig::use();
    FakeRig::framesToLetGo = 1000;
    go(far);
    CHECK(FakeRig::isBehind());
    CHECK(FakeRig::isHooked());
}

TEST(aTrailerThatStaysOnIsLetGoForTheWay) {
    FakeRig::use();
    FakeRig::setStays(1);
    CHECK(Player::teleport(FakeRig::start + Vec3{.z = 200.0F}));
    FakeRig::frames(5);
    CHECK(!FakeRig::isHooked());
    FakeRig::frames(100);
    CHECK(FakeRig::isBehind());
    CHECK(FakeRig::isHooked());
    CHECK_EQUAL(FakeRig::stays(), 1);
}

TEST(nothingHangsInTheAirAfterwards) {
    constexpr Vec3 up = FakeRig::start + Vec3{.z = 200.0F};
    const auto checkFalls = [] {
        for (const int32_t each : {lorry, trailer}) {
            CHECK(!FakeRig::isFrozen[each]);
            CHECK(!FakeRig::isAsleep[each]);
            CHECK(FakeRig::velocity[each].z < 0.0F);
        }
    };
    for (const int32_t framesToLetGo : {2, 1000}) {
        FakeRig::use();
        FakeRig::framesToLetGo = framesToLetGo;
        go(up);
        checkFalls();

        FakeRig::use();
        FakeRig::framesToLetGo = framesToLetGo;
        CHECK(Player::teleport(up));
        FakeRig::frames(framesToLetGo == 2 ? 10 : 25);
        CHECK(FakeRig::isFrozen[lorry]);
        CHECK(FakeRig::isFrozen[trailer]);
        stopTeleport();
        checkFalls();
    }
}

TEST(aTrailerThatIsLetGoLateIsHookedOnAgain) {
    FakeRig::use();
    FakeRig::framesToLetGo = 40;
    go(far);
    CHECK_EQUAL(FakeRig::attached, 1);
    CHECK(FakeRig::isHooked());
    CHECK(FakeRig::isBehind());
}

TEST(aTrailerThatIsGoneDoesNotHoldTheLorry) {
    FakeRig::use();
    CHECK(Player::teleport(far));
    FakeRig::frames(10);
    test::put(
        addresses::entityObject, +[](const Handle *entity) {
            const uint64_t slot = entity->lo - FakeRig::Vehicles::firstHandle;
            return slot == trailer ? 0
                   : slot < 3      ? FakeRig::Vehicles::object(static_cast<int32_t>(slot))
                                   : fake::entityObject(entity);
        });
    FakeRig::frames(50);
    CHECK(!Player::isTeleporting());
    CHECK(!FakeRig::isFrozen[lorry]);
    CHECK(!FakeRig::isHooked());
    CHECK_EQUAL(FakeRig::attached, 0);
}

TEST(aTrailerTipsOverLikeBefore) {
    for (const uint8_t stays : {uint8_t{0}, uint8_t{1}}) {
        FakeRig::use();
        FakeRig::setStays(stays);
        go(far);
        CHECK(FakeRig::isHooked());
        CHECK_EQUAL(FakeRig::stays(), stays);
    }
}

TEST(whatHangsOnAHookIsLetGo) {
    FakeRig::use();
    FakeRig::unhook();
    FakeRig::park(parked, FakeRig::start - Vec3{.y = 6.0F}, 0.0F);
    FakeRig::hangOnHook(parked);
    CHECK(Towing::of(FakeRig::Vehicles::entity(lorry)).hasLoad());
    go(far);
    CHECK_EQUAL(FakeRig::dropped, 1);
    CHECK(!Towing::of(FakeRig::Vehicles::entity(lorry)).hasLoad());
}

TEST(knowsWhatAVehiclePulls) {
    FakeRig::use();
    const Towing towing = Towing::of(FakeRig::Vehicles::entity(lorry));
    CHECK(towing.pulls(FakeRig::Vehicles::object(trailer)));
    CHECK(!towing.pulls(FakeRig::Vehicles::object(parked)));
    CHECK(!towing.pulls(0));
    CHECK(!towing.hasLoad());
    FakeRig::hangOnHook(parked);
    CHECK(towing.pulls(FakeRig::Vehicles::object(parked)));
    CHECK(Towing::of(FakeRig::Vehicles::entity(trailer)) == Towing{});
}
