#include "core/rig.hpp"

#include "ol/game.hpp"
#include "ol/memory.hpp"
#include "ol/towing.hpp"

namespace ol {

namespace {

VehiclePose axesOf(const Vehicle &vehicle) {
    return {.ground = vehicle.position(), .forward = vehicle.forward(), .right = vehicle.right()};
}

/* Seen from the axes: to the right, ahead and up. */
Vec3 into(const VehiclePose &axes, const Vec3 &way) {
    return {.x = way.dot(axes.right), .y = way.dot(axes.forward), .z = way.dot(axes.up())};
}

Vec3 outOf(const VehiclePose &axes, const Vec3 &seen) {
    return (axes.right * seen.x) + (axes.forward * seen.y) + (axes.up() * seen.z);
}

/* Up on the ground where that is higher than it was behind the vehicle, such as on a slope. */
VehiclePose settled(const VehiclePose &pose, const VehicleSize &size, const Entity &trailer) {
    constexpr float uneven = 0.3F; /* metres */
    VehiclePose onGround = pose;
    float bump = 0.0F;
    const bool hasGround = lieOnGround(onGround, size, trailer, bump);
    return hasGround && onGround.ground.z - pose.ground.z > uneven ? onGround : pose;
}

/* Walls and other vehicles count, but not the one that pulls it: a trailer may reach over its back. */
bool hasRoom(const VehiclePose &pose, const VehicleSize &size, const Vehicle &trailer, const Vehicle &puller) {
    constexpr float mayTouch = 0.3F; /* metres */
    constexpr float parts[] = {-1.0F, 0.0F, 1.0F};
    const VehicleSize inner = size.without(mayTouch);
    const Vec3 middle = pose.ground + (pose.up() * (size.height() * 0.5F));
    const Vec3 along = pose.forward * inner.halfLength();
    const Vec3 across = pose.right * inner.halfWidth();
    const auto isHit = [&trailer](const Vec3 &from, const Vec3 &to) {
        RayEnd end;
        return castRay(from, to, RayKind::World, trailer, end) && end.hit;
    };
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const float part : parts) {
        const Vec3 row = middle + (along * part);
        const Vec3 line = middle + (across * part);
        if (isHit(row - across, row + across) || isHit(line - along, line + along) ||
            isHit(line + along, line - along)) {
            return false;
        }
    }
    return !isHit(puller.position(), middle) && !isVehicleIn(pose, inner, trailer, puller);
}

} // namespace

void Rig::start(const Vehicle &puller) {
    *this = {};
    if (!puller || !areKnown(needs<Towing::needs>)) {
        return;
    }
    puller_ = puller;
    const Towing towing = Towing::of(puller);
    if (natives::vehicleDropLoad.isKnown() && towing.hasLoad()) {
        puller.dropLoad();
        hadLoad_ = true;
    }
    if (!towing.trailer() || !areKnown(needs<Vehicle::trailerNeeds, vehicleRoomNeeds>)) {
        return;
    }
    trailer_ = Entity::of(towing.trailer()).asVehicle();
    const VehiclePose axes = axesOf(puller);
    place_ = into(axes, trailer_.position() - axes.ground);
    forward_ = into(axes, trailer_.forward());
    right_ = into(axes, trailer_.right());
    stays_ = memory::read<uint8_t>(towing.hitch + Towing::trailerStays);
    memory::write<uint8_t>(towing.hitch + Towing::trailerStays, 0);
    puller.detachTrailer();
}

bool Rig::isLettingGo() const {
    return (trailer_ && puller_.hasTrailer()) || (hadLoad_ && Towing::of(puller_).hasLoad());
}

void Rig::hold() const {
    if (trailer_) {
        trailer_.setFrozen(true);
    }
}

void Rig::stopFall() const {
    if (trailer_ && natives::entitySetVelocity.isKnown()) {
        trailer_.setVelocity({});
    }
}

void Rig::land() {
    if (!trailer_) {
        return;
    }
    comes_ = follow();
    trailer_.setFrozen(false);
    landed_ = pacedFrames();
    isSettling_ = true;
    if (comes_) {
        hookOn();
    }
    rouse();
}

bool Rig::follow() const {
    constexpr float there = 0.5F; /* metres */
    if (!trailer_) {
        return false;
    }
    const VehiclePose axes = axesOf(puller_);
    const Vec3 position = axes.ground + outOf(axes, place_);
    if (trailer_.distanceTo(position) < there) {
        return true;
    }
    const VehicleSize size(trailer_);
    const VehiclePose wanted = size.poseAt(position, outOf(axes, forward_), outOf(axes, right_));
    const VehiclePose pose = settled(wanted, size, trailer_);
    if (!puller_.hasTrailer() && !hasRoom(pose, size, trailer_, puller_)) {
        return false;
    }
    putVehicle(trailer_, size, pose, false);
    stopFall();
    return true;
}

void Rig::update() {
    constexpr uint32_t mostFrames = 30;
    constexpr uint32_t framesBetween = 10;
    if (!isSettling_) {
        return;
    }
    const uint32_t since = pacedFrames() - landed_;
    isSettling_ = trailer_ && since < mostFrames;
    if (isSettling_ && comes_) {
        hookOn();
    }
    if (isSettling_ && since % framesBetween == 0) {
        rouse();
    }
}

/* Both were held still, and the game leaves them hanging in the air like that. */
void Rig::rouse() const {
    constexpr Vec3 down = {.z = -0.5F};
    constexpr float still = 0.1F; /* metres per second */
    if (!areKnown(needs<Entity::velocityNeeds, Entity::wakeNeeds>)) {
        return;
    }
    const Vehicle both[] = {puller_, trailer_};
    for (const Vehicle &vehicle : both) {
        if (vehicle && vehicle.speed() < still) {
            vehicle.wake();
            vehicle.setVelocity(down);
        }
    }
}

void Rig::hookOn() {
    if (!puller_.hasTrailer()) {
        puller_.attachTrailer(trailer_);
    }
    if (puller_.hasTrailer()) {
        memory::write<uint8_t>(Towing::of(puller_).hitch + Towing::trailerStays, stays_);
    }
}

} // namespace ol
