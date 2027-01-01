#include "ol/vehicle_room.hpp"

#include "ol/nearby.hpp"

namespace ol {

namespace {

constexpr float overTheKerb = 0.7F; /* metres */

/* How far a vehicle may move, along and across the road. */
struct Shift {
    float ahead;
    float aside; /* to the right */
};

bool isClear(const Vec3 &from, const Vec3 &to, const Entity &ignored) {
    RayEnd wall;
    return !castRay(from, to, RayKind::Solid, ignored, wall) || !wall.hit;
}

bool isWayClear(const VehiclePose &from, const VehiclePose &to, const Entity &ignored) {
    return isClear(from.ground + (from.up() * overTheKerb), to.ground + (to.up() * overTheKerb), ignored);
}

/* All around in one height, from the middle. */
bool isClearAround(const Vec3 &middle, const Vec3 &along, const Vec3 &across, const Entity &ignored) {
    const Vec3 back = along * -1.0F;
    const Vec3 left = across * -1.0F;
    const Vec3 ends[] = {
        along, back, across, left, along + across, along + left, back + across, back + left,
    };
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Vec3 &end : ends) {
        if (!isClear(middle, middle + end, ignored)) {
            return false;
        }
    }
    return isClear(middle + across + back, middle + across + along, ignored) &&
           isClear(middle + left + back, middle + left + along, ignored);
}

/* From the corners inwards, as a ray does not always meet what it starts in, such as a parked car. */
bool isClearInside(const Vec3 &middle, const Vec3 &along, const Vec3 &across, const Entity &ignored) {
    const Vec3 corner = along + across;
    const Vec3 other = along - across;
    return isClear(middle + corner, middle - corner, ignored) && isClear(middle - corner, middle + corner, ignored) &&
           isClear(middle + other, middle - other, ignored) && isClear(middle - other, middle + other, ignored);
}

/* So that it does not hang over the edge of a bridge. */
bool hasGroundBelow(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored) {
    const Vec3 along = pose.forward * size.halfLength();
    const Vec3 across = pose.right * size.halfWidth();
    Vec3 ground;
    return findGround(pose.ground + along + across, ignored, ground) &&
           findGround(pose.ground + along - across, ignored, ground) &&
           findGround(pose.ground - along + across, ignored, ground) &&
           findGround(pose.ground - along - across, ignored, ground);
}

/* A place next to where a vehicle is now. */
bool fitsBeside(const VehiclePose &from, const Vec3 &way, const VehicleSize &size, bool onGround, const Entity &ignored,
                VehiclePose &found) {
    VehiclePose pose = from.movedBy(way);
    if (!isWayClear(from, pose, ignored) || (onGround && !findGround(pose.ground, ignored, pose.ground)) ||
        (onGround && !hasGroundBelow(pose, size, ignored)) || !size.fitsIn(pose, ignored)) {
        return false;
    }
    found = pose;
    return true;
}

float moreOf(float now, float before) {
    return now > before ? now - before : 0.0F;
}

} // namespace

/* --- Pose and size --------------------------------------------------------------------------- */

Vec3 VehiclePose::up() const {
    return {
        .x = (right.y * forward.z) - (right.z * forward.y),
        .y = (right.z * forward.x) - (right.x * forward.z),
        .z = (right.x * forward.y) - (right.y * forward.x),
    };
}

VehiclePose VehiclePose::movedBy(const Vec3 &way) const {
    return {.ground = ground + way, .forward = forward, .right = right};
}

VehicleSize::VehicleSize(const Bounds &bounds) {
    if (!bounds) {
        return;
    }
    halfLength_ = (bounds.max.y - bounds.min.y) * 0.5F;
    halfWidth_ = (bounds.max.x - bounds.min.x) * 0.5F;
    height_ = bounds.max.z - bounds.min.z;
    bottom_ = {
        .x = (bounds.min.x + bounds.max.x) * 0.5F,
        .y = (bounds.min.y + bounds.max.y) * 0.5F,
        .z = bounds.min.z,
    };
}

Vec3 VehicleSize::toBottom(const VehiclePose &pose) const {
    return (pose.right * bottom_.x) + (pose.forward * bottom_.y) + (pose.up() * bottom_.z);
}

VehicleSize VehicleSize::without(float edge) const {
    VehicleSize smaller = *this;
    smaller.halfLength_ = moreOf(halfLength_, edge);
    smaller.halfWidth_ = moreOf(halfWidth_, edge);
    smaller.height_ = moreOf(height_, edge);
    return smaller;
}

VehiclePose VehicleSize::poseOf(const Vehicle &vehicle) const {
    return poseAt(vehicle.position(), vehicle.forward(), vehicle.right());
}

VehiclePose VehicleSize::poseAt(const Vec3 &position, const Vec3 &forward, const Vec3 &right) const {
    const VehiclePose pose = {.ground = position, .forward = forward, .right = right};
    return pose.movedBy(toBottom(pose));
}

Vec3 VehicleSize::positionIn(const VehiclePose &pose) const {
    return pose.ground - toBottom(pose);
}

bool VehicleSize::fitsIn(const VehiclePose &pose, const Entity &ignored) const {
    const Vec3 up = pose.up();
    const Vec3 along = pose.forward * halfLength_;
    const Vec3 across = pose.right * halfWidth_;
    const Vec3 low = pose.ground + (up * overTheKerb);
    const Vec3 roof = pose.ground + (up * (height_ > overTheKerb ? height_ : overTheKerb));
    return isClear(low, roof, ignored) && isClearAround(low, along, across, ignored) &&
           isClearInside(low, along, across, ignored) && isClearAround(roof, along, across, ignored) &&
           !isVehicleIn(pose, *this, ignored);
}

/* --- Room ------------------------------------------------------------------------------------ */

bool isVehicleIn(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored, const Entity &other) {
    constexpr float tallest = 4.0F;
    const uintptr_t own = ignored.object();
    const uintptr_t second = other.object();
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uintptr_t object : EntityList(EntityKind::Vehicle)) {
        const Vec3 way = objectPosition(object) - pose.ground;
        if (object != own && object != second && __builtin_fabsf(way.dot(pose.forward)) < size.halfLength() &&
            __builtin_fabsf(way.dot(pose.right)) < size.halfWidth() && __builtin_fabsf(way.z) < tallest) {
            return true;
        }
    }
    return false;
}

bool findGround(const Vec3 &place, const Entity &ignored, Vec3 &ground) {
    constexpr Vec3 above = {.z = 1.5F};
    constexpr Vec3 below = {.z = 0.8F};
    RayEnd found;
    if (!castRay(place + above, place - below, RayKind::World, ignored, found) || !found.hit) {
        return false;
    }
    ground = found.position;
    return true;
}

bool lieOnGround(VehiclePose &pose, const VehicleSize &size, const Entity &ignored, float &bump) {
    constexpr float corners[][2] = {{1.0F, 1.0F}, {1.0F, -1.0F}, {-1.0F, 1.0F}, {-1.0F, -1.0F}};
    constexpr float between[] = {0.5F, 0.0F, -0.5F}; /* steps are often there */
    const Vec3 along = pose.forward * size.halfLength();
    const Vec3 across = pose.right * size.halfWidth();
    Vec3 middle;
    Vec3 ahead; /* from the middle to its front */
    Vec3 aside;
    Vec3 ground;
    float twist = 0.0F;
    for (const auto &[front, side] : corners) {
        if (!findGround(pose.ground + (along * front) + (across * side), ignored, ground)) {
            return false;
        }
        middle += ground * 0.25F;
        ahead += ground * (0.25F * front);
        aside += ground * (0.25F * side);
        twist += ground.z * (0.25F * front * side);
    }
    bump = __builtin_fabsf(twist);
    for (const float part : between) {
        if (!findGround(pose.ground + (along * part), ignored, ground)) {
            return false;
        }
        const float off = __builtin_fabsf(ground.z - middle.z - (ahead.z * part));
        bump = off > bump ? off : bump;
    }
    pose.ground = middle;
    pose.forward = ahead.normalized();
    pose.right = (aside - (pose.forward * aside.dot(pose.forward))).normalized();
    return true;
}

bool findRoomInPlaceOf(const Vehicle &old, const VehicleSize &oldSize, const VehicleSize &size, bool onGround,
                       VehiclePose &pose) {
    constexpr Shift shifts[] = {
        {.ahead = 0.0F, .aside = 1.0F},  {.ahead = 0.0F, .aside = -1.0F}, {.ahead = 1.0F, .aside = 0.0F},
        {.ahead = -1.0F, .aside = 0.0F}, {.ahead = 1.0F, .aside = 1.0F},  {.ahead = 1.0F, .aside = -1.0F},
        {.ahead = 0.0F, .aside = 2.0F},  {.ahead = 0.0F, .aside = -2.0F},
    };
    const Vec3 ahead = pose.forward * (1.0F + moreOf(size.halfLength(), oldSize.halfLength()));
    const Vec3 aside = pose.right * (0.4F + moreOf(size.halfWidth(), oldSize.halfWidth()));
    const bool isSmaller = size.halfLength() <= oldSize.halfLength() && size.halfWidth() <= oldSize.halfWidth() &&
                           size.height() <= oldSize.height();
    if (isSmaller || size.fitsIn(pose, old)) {
        return true;
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Shift &shift : shifts) {
        if (fitsBeside(pose, (ahead * shift.ahead) + (aside * shift.aside), size, onGround, old, pose)) {
            return true;
        }
    }
    return false;
}

bool findRoomBehind(const Vehicle &vehicle, const VehiclePose &ahead, const VehicleSize &aheadSize,
                    const VehicleSize &size, bool onGround, VehiclePose &pose) {
    constexpr float gaps[] = {3.0F, 8.0F, 14.0F};
    constexpr float sides[] = {3.5F, 2.0F, 0.0F}; /* to the right */
    const float length = aheadSize.halfLength() + size.halfLength();
    for (const float gap : gaps) {
        for (const float side : sides) {
            const Vec3 way = (ahead.forward * -(length + gap)) + (ahead.right * side);
            if (fitsBeside(ahead, way, size, onGround, vehicle, pose)) {
                return true;
            }
        }
    }
    pose = ahead.movedBy(ahead.forward * -(length + gaps[0]));
    if (onGround) {
        findGround(pose.ground, vehicle, pose.ground);
    }
    return false;
}

void putVehicle(const Vehicle &vehicle, const VehicleSize &size, const VehiclePose &pose, bool onGround) {
    constexpr float wrongPlace = 1.0F; /* metres */
    const Vec3 position = size.positionIn(pose);
    vehicle.setPosition(position);
    vehicle.turnTo(pose.forward, pose.right);
    if (!onGround) {
        return;
    }
    vehicle.putOnGround(); /* the game knows better how far the wheels reach down */
    if (vehicle.distanceTo(position) > wrongPlace) {
        vehicle.setPosition(position);
        vehicle.turnTo(pose.forward, pose.right);
    }
}

} // namespace ol
