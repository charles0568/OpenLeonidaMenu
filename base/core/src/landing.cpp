#include "core/landing.hpp"

#include "ol/angle.hpp"
#include "ol/game.hpp"
#include "ol/motion.hpp"
#include "ol/player.hpp"
#include "ol/vehicle_list.hpp"

namespace ol {

namespace {

constexpr Vec3 overTheKerb = {.z = 0.7F};
constexpr float ringDistances[] = {2.5F, 5.0F, 7.5F, 10.0F, 13.0F, 16.0F, 20.0F, 25.0F}; /* metres */
constexpr int32_t ways = 12;                                                             /* around the place */
constexpr int32_t mostSpots = 1 + (count(ringDistances) * ways);

Vec3 turned(const Vec3 &way, float angle) {
    const float sine = sin(angle);
    const float cosine = cos(angle);
    return {.x = (way.x * cosine) - (way.y * sine), .y = (way.x * sine) + (way.y * cosine)};
}

/* Level, and to the north when it points straight up. */
VehiclePose poseOn(const Vec3 &ground, const Vec3 &forward) {
    const Vec3 level = forward.horizontal().normalized();
    const Vec3 front = level.lengthSquared() > 0.0F ? level : Vec3{.y = 1.0F};
    return {.ground = ground, .forward = front, .right = {.x = front.y, .y = -front.x}};
}

bool meetsWorld(const Vec3 &from, const Vec3 &to, const Entity &ignored) {
    RayEnd end;
    return castRay(from, to, RayKind::World, ignored, end) && end.hit;
}

/* A door mostly has one, and so has the inside of a shop. */
bool isUnderRoof(const VehiclePose &pose, const Entity &ignored) {
    constexpr Vec3 lowRoof = {.z = 4.5F};
    return meetsWorld(pose.ground + overTheKerb, pose.ground + lowRoof, ignored);
}

/* Rays close enough for a tree and low enough for a bench. Those along it also find what is at the start of the others,
 * where a ray may not see it. */
bool hasThinThing(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored) {
    constexpr float gap = 0.4F; /* metres */
    constexpr float sides[] = {-1.0F, 0.0F, 1.0F};
    const Vec3 low = pose.ground + (pose.up() * 0.4F);
    const Vec3 along = pose.forward * size.halfLength();
    const Vec3 across = pose.right * size.halfWidth();
    const auto isHit = [&low, &ignored](const Vec3 &from, const Vec3 &to) {
        RayEnd end;
        return castRay(low + from, low + to, RayKind::Solid, ignored, end) && end.hit;
    };
    const auto rows = static_cast<int32_t>(size.halfLength() * 2.0F / gap) + 1;
    for (int32_t row = 0; row <= rows; row++) {
        const Vec3 way = along * ((static_cast<float>(row) * 2.0F / static_cast<float>(rows)) - 1.0F);
        if (isHit(way - across, way + across)) {
            return true;
        }
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const float side : sides) {
        const Vec3 way = across * side;
        if (isHit(way - along, way + along) || isHit(way + along, way - along)) {
            return true;
        }
    }
    return false;
}

bool hasRoom(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored) {
    return size.fitsIn(pose, ignored) && !hasThinThing(pose, size, ignored);
}

bool isOnPerson(const VehiclePose &pose, const VehicleSize &size, const Vec3 &person) {
    constexpr float body = 0.7F; /* metres */
    const Vec3 way = person - pose.ground;
    return __builtin_fabsf(way.dot(pose.forward)) < size.halfLength() + body &&
           __builtin_fabsf(way.dot(pose.right)) < size.halfWidth() + body;
}

bool isLevel(const VehiclePose &pose, float bump) {
    constexpr float steepest = 0.25F; /* a quarter of a metre up on each metre */
    constexpr float highestBump = 0.15F;
    return __builtin_fabsf(pose.forward.z) < steepest && __builtin_fabsf(pose.right.z) < steepest && bump < highestBump;
}

} // namespace

bool standsOnWheels(VehicleModel model) {
    const VehicleInfo *const info = infoOf(model);
    return !info || (info->kind != VehicleKind::Boat && info->kind != VehicleKind::Train);
}

bool isBlocked(LandingWish &wish) {
    constexpr float mayTouch = 0.3F; /* metres */
    constexpr Vec3 reach = {.z = 3.0F};
    RayEnd below;
    if (!wish.size || !castRay(wish.place, wish.place - reach, RayKind::World, wish.ignored, below) || !below.hit) {
        return false;
    }
    wish.place = below.position;
    VehiclePose pose = poseOn(wish.place, wish.forward);
    float bump = 0.0F;
    lieOnGround(pose, wish.size, wish.ignored, bump);
    return (wish.isSomebodyThere && meetsWorld(wish.from, wish.place + overTheKerb, wish.ignored)) ||
           !hasRoom(pose, wish.size.without(mayTouch), wish.ignored);
}

bool findRoomNear(const Vec3 &wish, const Vec3 &forward, const Vec3 &from, const VehicleSize &size,
                  const Entity &ignored, VehiclePose &pose) {
    LandingWish landing = {
        .size = size,
        .ignored = ignored,
        .place = wish,
        .forward = forward,
        .from = from,
        .isSomebodyThere = true,
    };
    if (!isBlocked(landing)) {
        pose = poseOn(landing.place, forward);
        float bump = 0.0F;
        lieOnGround(pose, size, ignored, bump);
        return static_cast<bool>(size);
    }
    LandingSearch search;
    search.start(landing);
    LandingSearch::Result result = LandingSearch::Result::Looking;
    while (result == LandingSearch::Result::Looking) {
        result = search.update();
    }
    pose = search.pose();
    return result == LandingSearch::Result::Found;
}

/* --- The search ------------------------------------------------------------------------------ */

void LandingSearch::start(const LandingWish &wish) {
    wish_ = wish;
    next_ = 0;
    hasCovered_ = false;
}

LandingSearch::Result LandingSearch::update() {
    constexpr int32_t spotsPerFrame = 4;
    if (!wish_.size) {
        return Result::Nothing;
    }
    for (int32_t i = 0; i < spotsPerFrame && next_ < mostSpots; i++) {
        Vec3 spot;
        VehiclePose pose;
        if (!findSpot(next_++, spot) || !fitsAt(spot, pose)) {
            continue;
        }
        if (!isUnderRoof(pose, wish_.ignored)) {
            pose_ = pose;
            return Result::Found;
        }
        if (!hasCovered_) {
            pose_ = pose;
            hasCovered_ = true;
        }
    }
    if (next_ < mostSpots) {
        return Result::Looking;
    }
    return hasCovered_ ? Result::Found : Result::Nothing;
}

/* On the ground around the wish, with no wall before it: behind one there may be a room, or nothing at all. */
bool LandingSearch::findSpot(int32_t number, Vec3 &spot) const {
    constexpr float carLength = 4.0F; /* half of a long one */
    constexpr float farthest = 2.0F;  /* times as far for a plane */
    Vec3 way = wish_.place - wish_.from;
    if (number > 0) {
        const float scale = clamp(wish_.size.halfLength() / carLength, 1.0F, farthest);
        const float distance = List<const float>(ringDistances)[(number - 1) / ways] * scale;
        const float angle = static_cast<float>((number - 1) % ways) * (fullTurn / static_cast<float>(ways));
        way += turned(wish_.forward.horizontal().normalized(), angle) * distance;
    }
    spot = alongGround(wish_.from, way.horizontal());
    return !meetsWorld(wish_.from, spot + overTheKerb, wish_.ignored) && findGround(spot, wish_.ignored, spot);
}

bool LandingSearch::fitsAt(const Vec3 &spot, VehiclePose &pose) const {
    constexpr float turns[] = {0.0F, 90.0F * degree, 45.0F * degree, -45.0F * degree};
    const VehicleSize &size = wish_.size;
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const float turn : turns) {
        float bump = 0.0F;
        pose = poseOn(spot, turned(wish_.forward, turn));
        if (lieOnGround(pose, size, wish_.ignored, bump) && isLevel(pose, bump) &&
            !(wish_.isSomebodyThere && isOnPerson(pose, size, wish_.from)) && hasRoom(pose, size, wish_.ignored)) {
            return true;
        }
    }
    return false;
}

/* --- After it ------------------------------------------------------------------------------- */

void FallGuard::start(const Vehicle &vehicle, const Vec3 &place) {
    vehicle_ = vehicle;
    place_ = place;
    since_ = pacedFrames();
}

bool FallGuard::update() {
    constexpr uint32_t longest = 150;      /* frames */
    constexpr float slowestFall = 4.0F;    /* metres per second */
    constexpr Vec3 above = {.z = 1.5F};    /* of the place */
    constexpr Vec3 overRoof = {.z = 2.0F}; /* of the vehicle */
    if (!vehicle_) {
        return false;
    }
    if (pacedFrames() - since_ > longest) {
        stop();
        return false;
    }
    const Vec3 velocity = vehicle_.velocity();
    const bool isFalling = -velocity.z > slowestFall && -velocity.z > velocity.horizontalLength();
    if (!isFalling || Player::current().vehicle() != vehicle_) {
        return false;
    }
    const Vec3 position = vehicle_.position();
    const Vec3 from = Vec3{.x = position.x, .y = position.y, .z = place_.z} + above;
    const Vec3 to = position + overRoof;
    RayEnd ground;
    if (from.z <= to.z || !castRay(from, to, RayKind::World, vehicle_, ground) || !ground.hit) {
        return false;
    }
    putVehicle(vehicle_, VehicleSize(vehicle_), poseOn(ground.position, vehicle_.forward()), true);
    vehicle_.setVelocity({});
    vehicle_.setSpin(Vec3{});
    return true;
}

} // namespace ol
