#include "check.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <vector>

/* Where a vehicle comes down after a teleport, or when it is new. */

using namespace ol;

namespace {

/* What the game knows about the only model. */
struct Archetype {
    uint8_t unknown1[0x30] = {};
    Vec3 min = {.x = -1.0F, .y = -2.3F, .z = -0.5F};
    Vec3 max = {.x = 1.0F, .y = 2.3F, .z = 1.0F};
    uint8_t unknown2[0x10] = {};
    VehicleModel model = VehicleModel::None;
};

Archetype archetype;
constexpr uint32_t modelPlace = 1;
const Archetype *const infos[] = {nullptr, &archetype};

/* The game's hash table of models: one bucket, with the model at the first place. */
struct ModelTable {
    uint32_t unknown1 = 0;
    uint32_t buckets = 1; /* the table starts here */
    uint32_t unknown2 = 0;
    uint32_t count = 1;
    const VehicleModel *models = &archetype.model;
    uint64_t unknown3 = 0;
    const uint32_t *places = &modelPlace;
    uint8_t unknown4[0x38] = {};
};

struct InfoList {
    const Archetype *const *start = infos;
    uint32_t stride = sizeof(uintptr_t);
    uint32_t room = modelPlace + 1;
};

const ModelTable models;
const InfoList infoList;

/* Flat ground with boxes on it, the car of the player, and maybe a parked one. */
class FakeGround {
  public:
    using Cars = test::FakeEntities<3>;
    using OnGround = test::Recorded<natives::vehicleOnGround>;

    struct Box {
        Vec3 min;
        Vec3 max;
        bool isVehicle = false;
    };

    static constexpr float ground = 5.0F;
    static constexpr float halfWidth = 1.0F;
    static constexpr float halfLength = 2.3F;
    static constexpr float height = 1.5F;
    static constexpr float middle = 0.5F; /* of the car, above the ground */

    static inline std::vector<Box> boxes;
    static inline bool isLoaded;
    static inline float slope; /* metres up on each metre to the east */
    static inline Vec3 place;  /* of the car */
    static inline Vec3 forward;
    static inline std::optional<Vec3> person; /* who stands somewhere else than the car */
    static inline Vec3 speed;
    static inline int32_t rays;

    static void use(const char *settings = nullptr) {
        using test::put;
        test::start(settings);
        boxes.clear();
        isLoaded = true;
        slope = 0.0F;
        place = {.x = 900.0F, .y = 900.0F, .z = ground + middle};
        forward = {.y = 1.0F};
        speed = {};
        person.reset();
        rays = 0;
        Cars::use(EntityKind::Vehicle);
        writeCar();
        OnGround::use();
        test::Recorded<natives::entityFreeze>::use();
        test::Recorded<natives::entitySpin>::use();
        test::Recorded<natives::pedVehicle>::use();
        test::Recorded<natives::pedVehicle>::result = Cars::firstHandle;
        put(values::entityArchetype, 0x20);
        put(values::entityRight, 0x40);
        put(values::entityForward, 0x50);
        put(values::entityPlace, placeField);
        put(natives::entityPosition, answerPlace);
        put(natives::entityVelocity, answer<speed>);
        put(natives::entitySetVelocity, setSpeed);
        put(natives::entitySetPosition, move);
        put(natives::entityMove, move);
        put(natives::entityRotate, turn);
        put(natives::surfaceHeight, answerSurface);
        put(natives::rayStart, startRay);
        put(natives::rayResult, answerRay);
    }

    /* A larger one, all around the place. */
    static void park(const Vec3 &where) {
        constexpr Vec3 half = {.x = halfWidth + 0.1F, .y = halfLength + 0.3F};
        boxes.push_back({.min = where - half, .max = where + half + Vec3{.z = height}, .isVehicle = true});
        Cars::set(1, fake::kindField, EntityKind::Vehicle);
        Cars::set(1, placeField, where);
    }

    /* Whether the car stands there without touching anything. */
    static bool isFree() {
        const bool isAcross = std::abs(forward.x) > 0.9F;
        const float x = isAcross ? halfLength : halfWidth;
        const float y = isAcross ? halfWidth : halfLength;
        return std::ranges::none_of(boxes, [x, y](const Box &box) {
            return place.x + x > box.min.x && place.x - x < box.max.x && place.y + y > box.min.y &&
                   place.y - y < box.max.y && box.min.z < ground + height;
        });
    }

    static bool isAt(const Vec3 &wanted) { return (place - wanted).horizontalLength() < 0.01F; }

    /* Somebody on foot, for whom the game can make another one of the same size. */
    static void walk(const Vec3 &where, VehicleModel model) {
        using test::put;
        person = where;
        made.reset();
        archetype.model = model;
        test::Recorded<natives::pedVehicle>::result = 0;
        test::Recorded<natives::modelRequest>::use();
        test::Recorded<natives::modelRelease>::use();
        test::Recorded<natives::modelLoaded>::use();
        test::Recorded<natives::modelLoaded>::result = 1;
        put(addresses::modelTable, &models.buckets);
        put(addresses::modelList, &infoList);
        put(addresses::vehicleCreate, create);
        put(values::entityId, 0x9c);
        put(values::archetypeModel, offsetof(Archetype, model));
    }

    static inline std::optional<Vec3> made; /* where the game was told to make it */

  private:
    static constexpr size_t placeField = 0x70;

    static int32_t create(const detail::VehicleOptions *options, const void * /*extras*/,
                          detail::VehicleAnswer *answer) {
        made = Vec3{.x = options->position[0], .y = options->position[1], .z = options->position[2]};
        place = *made;
        forward = {.x = -std::sin(options->heading), .y = std::cos(options->heading)};
        Cars::set(2, fake::kindField, EntityKind::Vehicle);
        Cars::set(2, 0x20, reinterpret_cast<uintptr_t>(&archetype));
        Cars::set(2, 0x9c, uint32_t{7});
        Cars::set(2, placeField, place);
        *answer = detail::VehicleAnswer::Queued;
        return 1;
    }

    static void writeCar() {
        Cars::set(0, fake::kindField, EntityKind::Vehicle);
        Cars::set(0, 0x20, reinterpret_cast<uintptr_t>(&archetype));
        writeWay();
    }

    static void writeWay() {
        Cars::set(0, 0x40, Vec3{.x = forward.y, .y = -forward.x});
        Cars::set(0, 0x50, forward);
    }

    static float groundAt(const Vec3 &where) { return ground + (where.x * slope); }

    template <Vec3 &value> static void answer(NativeContext *context) {
        std::memcpy(context->result, &value, sizeof value);
    }

    static void answerPlace(NativeContext *context) {
        const Vec3 where = person && context->args[0].u == fake::player.lo ? *person : place;
        std::memcpy(context->result, &where, sizeof where);
    }

    static void setSpeed(NativeContext *context) { std::memcpy(&speed, &context->args[2], sizeof speed); }

    static void move(NativeContext *context) { std::memcpy(&place, &context->args[2], sizeof place); }

    static void turn(NativeContext *context) {
        Vec3 rotation;
        std::memcpy(&rotation, &context->args[2], sizeof rotation);
        forward = {.x = -std::sin(rotation.z), .y = std::cos(rotation.z)};
        writeWay();
    }

    static void answerSurface(NativeContext *context) {
        Vec3 where;
        std::memcpy(&where, context->args, sizeof where);
        const float found = isLoaded ? groundAt(where) : 0.0F; /* the sea */
        std::memcpy(context->args[3].p, &found, sizeof found);
        context->result[0].u = where.z >= found ? 1 : 0;
    }

    static void startRay(NativeContext *context) {
        std::memcpy(&from, &context->args[0], sizeof from);
        std::memcpy(&to, &context->args[2], sizeof to);
        kind = static_cast<RayKind>(context->args[4].i);
        rays++;
        context->result[0].i = 1;
    }

    /* Which part of the way is before the box, unless it starts inside: the game does not see that either. */
    static std::optional<float> hit(const Box &box) {
        float first = 0.0F;
        float last = 1.0F;
        const auto cut = [&first, &last](float start, float end, float min, float max) {
            const float way = end - start;
            if (std::abs(way) < 1e-5F) {
                last = start < min || start > max ? -1.0F : last;
                return;
            }
            const float in = (min - start) / way;
            const float out = (max - start) / way;
            first = std::max(first, std::min(in, out));
            last = std::min(last, std::max(in, out));
        };
        cut(from.x, to.x, box.min.x, box.max.x);
        cut(from.y, to.y, box.min.y, box.max.y);
        cut(from.z, to.z, box.min.z, box.max.z);
        return first <= last && first > 0.0F ? std::optional(first) : std::nullopt;
    }

    static void answerRay(NativeContext *context) {
        float nearest = 2.0F;
        const float above = from.z - groundAt(from);
        const float below = to.z - groundAt(to);
        if (isLoaded && above >= 0.0F && below < 0.0F) {
            nearest = above / (above - below);
        }
        for (const Box &box : boxes) {
            if (box.isVehicle && kind == RayKind::World) {
                continue;
            }
            nearest = std::min(nearest, hit(box).value_or(nearest));
        }
        const bool isHit = nearest <= 1.0F;
        *static_cast<int32_t *>(context->args[1].p) = isHit ? 1 : 0;
        *static_cast<Vec3 *>(context->args[2].p) = isHit ? from + ((to - from) * nearest) : to;
        context->result[0].i = 2;
    }

    static inline Vec3 from;
    static inline Vec3 to;
    static inline RayKind kind;
};

constexpr Vec3 door = {.x = 100.0F, .y = -200.0F, .z = FakeGround::ground + 1.0F};

/* The front of a shop, which goes on to the north, just before the door. */
constexpr FakeGround::Box shop = {.min = {.x = 80.0F, .y = -199.0F}, .max = {.x = 120.0F, .y = -170.0F, .z = 30.0F}};

void go(const Vec3 &place, Arrival arrival) {
    CHECK(Player::teleport(place, arrival));
    test::frames(80);
    CHECK(!Player::isTeleporting());
}

} // namespace

TEST(aVehicleStandsAtThePlaceWhenItFits) {
    FakeGround::use();
    go(door, Arrival::Nearby);
    CHECK(FakeGround::isAt(door));
    CHECK_EQUAL(FakeGround::place.z, FakeGround::ground + FakeGround::middle);
    CHECK(FakeGround::OnGround::count > 0);
}

TEST(aVehicleTurnsToFitBeforeADoor) {
    FakeGround::use();
    FakeGround::boxes = {shop};
    go(door, Arrival::Nearby);
    CHECK(FakeGround::isFree());
    CHECK((FakeGround::place - door).horizontalLength() < 3.0F);
    CHECK(std::abs(FakeGround::forward.x) > 0.9F); /* along the wall */
}

TEST(aVehicleGoesOutFromUnderACanopy) {
    FakeGround::use();
    FakeGround::boxes = {shop,
                         {.min = {.x = 90.0F, .y = -205.0F, .z = FakeGround::ground + 3.0F},
                          .max = {.x = 110.0F, .y = -199.0F, .z = FakeGround::ground + 3.5F}}};
    go(door, Arrival::Nearby);
    CHECK(FakeGround::isFree());
    CHECK(FakeGround::place.y < -205.0F);
    CHECK_EQUAL(FakeGround::place.z, FakeGround::ground + FakeGround::middle);
}

TEST(aVehicleStaysUnderARoofThatIsEverywhere) {
    FakeGround::use();
    FakeGround::boxes = {{.min = {.x = 0.0F, .y = -300.0F, .z = FakeGround::ground + 3.0F},
                          .max = {.x = 200.0F, .y = -100.0F, .z = FakeGround::ground + 3.5F}}};
    go(door, Arrival::Nearby);
    CHECK(FakeGround::isAt(door));
}

TEST(aVehicleDoesNotLandOnAnother) {
    FakeGround::use();
    FakeGround::park(door);
    go(door, Arrival::Nearby);
    CHECK(!FakeGround::isAt(door));
    CHECK(FakeGround::isFree());
}

TEST(aVehicleDoesNotStandOnSteps) {
    FakeGround::use();
    /* One metre high, from the west. */
    FakeGround::boxes = {
        {.min = {.x = 99.0F, .y = -210.0F}, .max = {.x = 140.0F, .y = -190.0F, .z = FakeGround::ground + 0.4F}},
        {.min = {.x = 99.5F, .y = -210.0F}, .max = {.x = 140.0F, .y = -190.0F, .z = FakeGround::ground + 0.7F}},
        {.min = {.x = 100.0F, .y = -210.0F}, .max = {.x = 140.0F, .y = -190.0F, .z = FakeGround::ground + 1.0F}}};
    go(door, Arrival::Nearby);
    CHECK(FakeGround::isFree() || FakeGround::place.x - FakeGround::halfLength > 99.9F);
}

TEST(aVehicleGoesToTheDoorWhenThereIsNoRoom) {
    FakeGround::use();
    FakeGround::slope = 0.5F;
    const Vec3 steep = door + Vec3{.z = door.x * FakeGround::slope};
    go(steep, Arrival::Nearby);
    CHECK(FakeGround::isAt(steep));
    CHECK_EQUAL(FakeGround::place.z, steep.z);
    CHECK_EQUAL(FakeGround::OnGround::count, 0);
}

TEST(aVehicleWaitsForTheGroundAndNotForTheSea) {
    FakeGround::use();
    FakeGround::isLoaded = false;
    CHECK(Player::teleport(door, Arrival::Nearby));
    test::frames(100);
    CHECK(Player::isTeleporting());
    FakeGround::isLoaded = true;
    test::frames(20);
    CHECK(!Player::isTeleporting());
    CHECK(FakeGround::isAt(door));

    FakeGround::isLoaded = false;
    CHECK(Player::teleport(door + Vec3{.x = 50.0F}, Arrival::Nearby));
    test::frames(200);
    CHECK(FakeGround::isAt(door + Vec3{.x = 50.0F})); /* there is none */
}

TEST(aVehicleLandsExactlyUnlessSomethingIsInTheWay) {
    FakeGround::use();
    const Vec3 saved = door + Vec3{.z = -0.4F};
    go(saved, Arrival::Exact);
    CHECK_EQUAL(FakeGround::place.x, saved.x);
    CHECK_EQUAL(FakeGround::place.z, saved.z);
    CHECK_EQUAL(FakeGround::OnGround::count, 0);

    /* It may be close to a wall, and on a hill. */
    FakeGround::boxes = {{.min = {.x = door.x + 0.9F, .y = -300.0F}, .max = {.x = 120.0F, .y = -100.0F, .z = 30.0F}}};
    go(saved, Arrival::Exact);
    CHECK_EQUAL(FakeGround::place.x, saved.x);
    FakeGround::boxes.clear();
    FakeGround::slope = 0.5F;
    const Vec3 hill = saved + Vec3{.z = saved.x * FakeGround::slope};
    go(hill, Arrival::Exact);
    CHECK_EQUAL(FakeGround::place.z, hill.z);

    FakeGround::slope = 0.0F;
    FakeGround::boxes = {shop};
    go(saved, Arrival::Exact);
    CHECK(FakeGround::isFree());
    CHECK((FakeGround::place - saved).horizontalLength() < 3.0F);

    const Vec3 inTheAir = door + Vec3{.z = 60.0F};
    go(inTheAir, Arrival::Exact);
    CHECK_EQUAL(FakeGround::place.z, inTheAir.z);
}

TEST(aPersonStandsRightAtTheDoor) {
    FakeGround::use();
    test::Recorded<natives::pedVehicle>::result = 0;
    FakeGround::boxes = {shop};
    go(door, Arrival::Nearby);
    CHECK_EQUAL(FakeGround::place.x, door.x);
    CHECK_EQUAL(FakeGround::place.y, door.y);
    CHECK_EQUAL(FakeGround::place.z, door.z);
    CHECK_EQUAL(FakeGround::rays, 0);
}

TEST(looksForRoomInSmallParts) {
    FakeGround::use();
    FakeGround::slope = 0.5F;
    CHECK(Player::teleport(door + Vec3{.z = door.x * FakeGround::slope}, Arrival::Nearby));
    int32_t most = 0;
    while (Player::isTeleporting()) {
        FakeGround::rays = 0;
        test::frame();
        most = std::max(most, FakeGround::rays);
    }
    CHECK(most < 700);
}

TEST(putsAVehicleBackThatFellThroughTheGround) {
    constexpr Vec3 falling = {.z = -10.0F};
    FakeGround::use();
    go(door, Arrival::Exact);
    FakeGround::isLoaded = false;
    FakeGround::place.z = FakeGround::ground - 8.0F;
    FakeGround::speed = falling;
    test::frames(5);
    CHECK_EQUAL(FakeGround::place.z, FakeGround::ground - 8.0F);
    FakeGround::isLoaded = true;
    test::frame();
    CHECK_EQUAL(FakeGround::place.z, FakeGround::ground + FakeGround::middle);
    CHECK_EQUAL(FakeGround::speed.z, 0.0F);

    /* Down a road into a tunnel. */
    FakeGround::place.z = FakeGround::ground - 8.0F;
    FakeGround::speed = {.x = 30.0F, .z = -5.0F};
    test::frame();
    CHECK_EQUAL(FakeGround::place.z, FakeGround::ground - 8.0F);

    /* Much later it is none of our business. */
    test::frames(200);
    FakeGround::speed = falling;
    test::frame();
    CHECK_EQUAL(FakeGround::place.z, FakeGround::ground - 8.0F);
}

/* --- New ones -------------------------------------------------------------------------------- */

namespace {

constexpr Vec3 person = {.x = 100.0F, .y = -210.0F, .z = FakeGround::ground + 1.0F};
constexpr Vec3 ahead = {.x = 100.0F, .y = -204.0F, .z = FakeGround::ground + 1.0F};

/* Returns the frames that it takes to ask the game for it. */
int32_t make(VehicleRequest request) {
    static bool isMade;
    int32_t frames = 0;
    isMade = false;
    request.position = ahead;
    request.forward = {.y = 1.0F};
    FakeGround::walk(person, request.model);
    CHECK(requestVehicle(
        request, [](const Vehicle & /*vehicle*/, VehicleResult result) { isMade = result == VehicleResult::Made; }));
    while (!FakeGround::made && frames < 100) {
        test::frame();
        frames++;
    }
    test::frames(3);
    CHECK(isMade);
    return frames;
}

int32_t makeCar() {
    return make({.model = VehicleModel::Baller, .seenFrom = person});
}

bool isMadeAhead() {
    return FakeGround::made && FakeGround::made->distance(ahead) < 0.001F;
}

} // namespace

TEST(aNewVehicleAppearsAtOnceWhereItIsWanted) {
    FakeGround::use();
    CHECK_EQUAL(makeCar(), 2);
    CHECK(isMadeAhead());
    CHECK_EQUAL(FakeGround::forward.y, 1.0F);
}

TEST(aNewVehicleIsNotMadeAroundATree) {
    for (float aside = -0.7F; aside < 0.7F; aside += 0.17F) {
        FakeGround::use();
        const Vec3 trunk = ahead + Vec3{.x = aside, .y = 1.3F + (aside * 0.5F), .z = -1.0F};
        FakeGround::boxes = {{.min = trunk - Vec3{.x = 0.2F, .y = 0.2F}, .max = trunk + Vec3{0.2F, 0.2F, 8.0F}}};
        makeCar();
        CHECK(FakeGround::isFree());
        CHECK((FakeGround::place - ahead).horizontalLength() < 6.0F);
    }
}

TEST(aNewVehicleIsNotMadeOnABench) {
    FakeGround::use();
    FakeGround::boxes = {
        {.min = {.x = 99.0F, .y = -202.4F}, .max = {.x = 101.0F, .y = -202.0F, .z = FakeGround::ground + 0.5F}}};
    makeCar();
    CHECK(FakeGround::isFree());
}

TEST(aNewVehicleIsNotMadeInABar) {
    FakeGround::use();
    /* The wall of a large room. */
    FakeGround::boxes = {{.min = {.x = 60.0F, .y = -208.0F}, .max = {.x = 140.0F, .y = -207.8F, .z = 20.0F}}};
    makeCar();
    CHECK(FakeGround::isFree());
    CHECK(FakeGround::place.y < -208.0F);
    const Vec3 way = FakeGround::place - person;
    CHECK(std::abs(way.x) > FakeGround::halfWidth || std::abs(way.y) > FakeGround::halfWidth); /* not on the player */
}

TEST(aNewVehicleWithoutAPlayerInSightGoesBesideWhatIsThere) {
    FakeGround::use();
    FakeGround::park(ahead);
    make({.model = VehicleModel::Baller});
    CHECK(!isMadeAhead());
    CHECK(FakeGround::isFree());
    CHECK((FakeGround::place - ahead).horizontalLength() < 8.0F);
}

TEST(aNewVehicleAppearsWhereItIsWantedWithoutRoom) {
    FakeGround::use();
    FakeGround::boxes = {{.min = {.x = 0.0F, .y = -300.0F, .z = FakeGround::ground + 0.9F},
                          .max = {.x = 200.0F, .y = -100.0F, .z = FakeGround::ground + 0.95F}}};
    CHECK(makeCar() < 60);
    CHECK(isMadeAhead());
}

TEST(someNewVehiclesAreNotMoved) {
    FakeGround::use();
    FakeGround::park(ahead);
    make({.model = vehiclesOf(VehicleKind::Boat)[0].model, .seenFrom = person});
    CHECK(isMadeAhead());

    FakeGround::use();
    FakeGround::park(ahead);
    make({.model = VehicleModel::Buzzard, .seenFrom = person, .inTheAir = true});
    CHECK(isMadeAhead());
}
