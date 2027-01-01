#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <optional>
#include <vector>

/* A teleport over a short way, which stays at the height of the player. */

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;
using VehicleOf = test::Recorded<natives::pedVehicle>;

/* Ground that may rise or fall, with floors over it. The sea goes on below the ground, where no ray meets it. */
class FakeLand {
  public:
    struct Floor {
        float height;
        float from = -1000.0F; /* to the east */
        float to = 1000.0F;
        float thickness = 0.3F;
    };

    static constexpr float sea = 0.0F;
    static constexpr float usual = 20.0F;

    static inline float ground;                /* where the player starts */
    static inline std::optional<float> beyond; /* the ground from 10 metres on, or none at all */
    static inline std::vector<Floor> floors;
    static inline bool isLoaded; /* where the player goes; the sea is there before */
    static inline Vec3 player;

    static void use(float feet = usual) {
        test::start();
        Place::use();
        VehicleOf::use();
        ground = usual;
        beyond = usual;
        floors.clear();
        isLoaded = true;
        player = {.z = feet + 1.0F};
        test::put(natives::entityPosition, answerPosition);
        test::put(natives::surfaceHeight, answerSurface);
        test::put(natives::rayStart, startRay);
        test::put(natives::rayResult, answerRay);
    }

  private:
    static constexpr float edge = 10.0F;

    static bool isThere(float x) { return isLoaded || x < edge; }

    /* The highest thing that a way down meets. */
    static std::optional<float> solidBelow(const Vec3 &place) {
        std::optional<float> highest = place.x < edge ? std::optional(ground) : beyond;
        if (highest && *highest > place.z) {
            highest.reset();
        }
        for (const Floor &floor : floors) {
            const float met = std::min(floor.height, place.z);
            if (place.x >= floor.from && place.x <= floor.to && met >= floor.height - floor.thickness) {
                highest = std::max(highest.value_or(met), met);
            }
        }
        return isThere(place.x) ? highest : std::nullopt;
    }

    static void answerPosition(NativeContext *context) { std::memcpy(context->result, &player, sizeof player); }

    static void answerSurface(NativeContext *context) {
        Vec3 place;
        std::memcpy(&place, context->args, sizeof place);
        const float found = std::max(solidBelow(place).value_or(sea), sea);
        std::memcpy(context->args[3].p, &found, sizeof found);
        context->result[0].u = place.z >= found ? 1 : 0;
    }

    static void startRay(NativeContext *context) {
        std::memcpy(&from, &context->args[0], sizeof from);
        std::memcpy(&to, &context->args[2], sizeof to);
        context->result[0].i = 1;
    }

    static void answerRay(NativeContext *context) {
        const std::optional<float> met = solidBelow(from);
        const bool isHit = met && *met >= to.z;
        *static_cast<int32_t *>(context->args[1].p) = isHit ? 1 : 0;
        *static_cast<Vec3 *>(context->args[2].p) = {.x = to.x, .y = to.y, .z = isHit ? *met : to.z};
        context->result[0].i = 2;
    }

    static inline Vec3 from;
    static inline Vec3 to;
};

constexpr float way = 30.0F;
constexpr float middle = 1.0F; /* of a person, above their feet */

void goForward() {
    CHECK(Player::teleport(FakeLand::player + Vec3{.x = way}, Arrival::Level));
}

/* The height at which the player comes out. */
float heightAfter(int32_t frames = 60) {
    goForward();
    test::frames(frames);
    CHECK(!Player::isTeleporting());
    CHECK_EQUAL(Place::argument<Vec3>(2).x, way);
    return Place::argument<Vec3>(2).z;
}

} // namespace

TEST(staysOnFlatGround) {
    FakeLand::use();
    CHECK_EQUAL(heightAfter(20), FakeLand::usual + middle);
}

TEST(goesUpAndDownWithTheGround) {
    for (const float height : {12.0F, 18.0F, 19.0F, 20.5F, 21.5F, 23.0F, 28.0F, 60.0F, 190.0F}) {
        FakeLand::use();
        FakeLand::beyond = height;
        CHECK_EQUAL(heightAfter(), height + middle);
    }
}

/* The water below the ground is then where a floor could be. */
TEST(doesNotTakeTheSeaBelowAHillForAFloor) {
    FakeLand::use(1.0F);
    FakeLand::ground = 1.0F;
    FakeLand::beyond = 6.0F;
    CHECK_EQUAL(heightAfter(), 6.0F + middle);
}

TEST(landsOnAHillAndNotOnTheBridgeOverIt) {
    FakeLand::use();
    FakeLand::beyond = 25.0F;
    FakeLand::floors = {{.height = 40.0F}};
    CHECK_EQUAL(heightAfter(), 25.0F + middle);
}

TEST(landsOnTheFloorOfAHouseOnAHill) {
    FakeLand::use();
    FakeLand::beyond = 25.9F;
    FakeLand::floors = {{.height = 26.4F, .from = 15.0F}};
    CHECK_EQUAL(heightAfter(), 26.4F + middle);
}

TEST(staysInTheSameStorey) {
    constexpr float storeys[] = {20.2F, 23.5F, 26.8F, 30.1F};
    for (const float feet : {storeys[0], storeys[1], storeys[2]}) {
        FakeLand::use(feet);
        for (const float height : storeys) {
            FakeLand::floors.push_back({.height = height});
        }
        CHECK_EQUAL(heightAfter(20), feet + middle);
    }
}

TEST(goesDownToTheStreetFromAnUpperFloor) {
    FakeLand::use(30.0F);
    FakeLand::floors = {{.height = 30.0F, .to = 20.0F}};
    CHECK_EQUAL(heightAfter(), FakeLand::usual + middle);
}

TEST(staysOnABridgeAndBelowIt) {
    for (const float feet : {30.0F, FakeLand::usual}) {
        FakeLand::use(feet);
        FakeLand::floors = {{.height = 30.0F}};
        CHECK_EQUAL(heightAfter(20), feet + middle);
    }
}

TEST(staysInATunnel) {
    FakeLand::use();
    FakeLand::beyond = 50.0F;
    FakeLand::floors = {{.height = FakeLand::usual}, {.height = 26.0F}};
    CHECK_EQUAL(heightAfter(20), FakeLand::usual + middle);
}

TEST(goesDownInAHallAndNotOntoItsRoof) {
    FakeLand::use(25.0F);
    FakeLand::floors = {{.height = 25.0F, .to = 20.0F}, {.height = 28.0F}};
    CHECK_EQUAL(heightAfter(), FakeLand::usual + middle);
}

TEST(keepsTheHeightInTheAir) {
    for (const float height : {12.0F, 28.0F, 38.0F}) {
        FakeLand::use(40.0F);
        FakeLand::beyond = height;
        CHECK_EQUAL(heightAfter(), 40.0F + middle);
    }
    FakeLand::use(40.0F);
    FakeLand::floors = {{.height = 60.0F}}; /* below a bridge */
    CHECK_EQUAL(heightAfter(), 40.0F + middle);
}

TEST(doesNotFlyIntoAHill) {
    for (const float height : {40.5F, 41.5F, 70.0F}) {
        FakeLand::use(40.0F);
        FakeLand::beyond = height;
        CHECK_EQUAL(heightAfter(), height + middle);
    }
}

TEST(aBoatStaysOnTheSea) {
    FakeLand::use(-0.5F);
    FakeLand::ground = -30.0F;
    FakeLand::beyond = -4.0F;
    CHECK_EQUAL(heightAfter(), 0.5F);

    /* Without any ground under the sea. */
    FakeLand::ground = -2000.0F;
    FakeLand::beyond.reset();
    CHECK_EQUAL(heightAfter(70), 0.5F);

    FakeLand::beyond = 3.0F;
    CHECK_EQUAL(heightAfter(), 3.0F + middle);
}

TEST(aDiverKeepsTheDepth) {
    FakeLand::use(-12.0F);
    FakeLand::ground = -13.0F;
    FakeLand::beyond = -40.0F;
    CHECK_EQUAL(heightAfter(), -12.0F + middle);
}

TEST(goesOntoTheSeaFromTheLand) {
    FakeLand::use();
    FakeLand::beyond = -8.0F;
    CHECK_EQUAL(heightAfter(), FakeLand::sea + middle);
}

TEST(waitsForTheGroundThatLoadsLate) {
    for (const float height : {FakeLand::usual, 28.0F, 12.0F}) {
        FakeLand::use();
        FakeLand::beyond = height;
        FakeLand::isLoaded = false;
        goForward();
        test::frames(100);
        CHECK(Player::isTeleporting());
        CHECK_EQUAL(Place::count, 0);
        FakeLand::isLoaded = true;
        test::frames(40);
        CHECK(!Player::isTeleporting());
        CHECK_EQUAL(Place::argument<Vec3>(2).z, height + middle);
    }
}

/* The roof may be there first. */
TEST(waitsForTheFloorBelowARoof) {
    FakeLand::use();
    FakeLand::beyond.reset();
    FakeLand::floors = {{.height = 26.0F}};
    goForward();
    test::frames(25);
    CHECK(Player::isTeleporting());
    FakeLand::beyond = FakeLand::usual;
    test::frames(20);
    CHECK_EQUAL(Place::argument<Vec3>(2).z, FakeLand::usual + middle);
}

TEST(goesBackWhenThereIsNothingAhead) {
    FakeLand::use();
    FakeLand::beyond.reset();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            Vec3 place;
            std::memcpy(&place, context->args, sizeof place);
            std::memcpy(context->args[3].p, &FakeLand::ground, sizeof FakeLand::ground);
            context->result[0].u = place.x < 10.0F ? 1 : 0;
        });
    goForward();
    test::frames(310);
    CHECK(!Player::isTeleporting());
    CHECK_EQUAL(Place::argument<Vec3>(2).x, 0.0F);
    CHECK_EQUAL(Place::argument<Vec3>(2).z, FakeLand::player.z);
    CHECK(test::game.message.find("nothing to stand on") != std::string::npos);
}

TEST(aVehicleGoesUpAndDownWithTheGroundToo) {
    constexpr uint64_t car = 0x101;
    constexpr float middleOfTruck = 1.6F;
    for (const float height : {12.0F, 19.0F, 20.0F, 21.5F, 28.0F}) {
        FakeLand::use();
        FakeLand::player.z = FakeLand::usual + middleOfTruck;
        FakeLand::beyond = height;
        VehicleOf::result = car;
        CHECK_EQUAL(heightAfter(), height + middleOfTruck);
        CHECK_EQUAL(Place::args[0].u, car);
    }
}
