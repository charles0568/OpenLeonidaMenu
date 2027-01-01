#pragma once

#include "ol/prop.hpp"
#include "ol/ray.hpp"
#include "ol/vehicle.hpp"

/* Where a vehicle fits, from the size of its model. */

namespace ol {

/* How a vehicle stands in the world. */
struct VehiclePose {
    Vec3 ground; /* below its middle, where the wheels stand */
    Vec3 forward;
    Vec3 right;

    [[nodiscard]] Vec3 up() const;

    /* The same one somewhere else. */
    [[nodiscard]] VehiclePose movedBy(const Vec3 &way) const;
};

/* In metres. */
class VehicleSize {
  public:
    VehicleSize() = default;
    explicit VehicleSize(const Vehicle &vehicle) : VehicleSize(propBounds(vehicle)) {}
    explicit VehicleSize(VehicleModel model) : VehicleSize(modelBounds(static_cast<uint64_t>(model))) {}

    /* False for a model without a size. */
    explicit operator bool() const { return height_ > 0.0F; }

    [[nodiscard]] float halfLength() const { return halfLength_; }
    [[nodiscard]] float halfWidth() const { return halfWidth_; }
    [[nodiscard]] float height() const { return height_; }

    /* The same with less of it on each side, for what may touch it. */
    [[nodiscard]] VehicleSize without(float edge) const;

    /* Whether nothing is in the way of one that stands like that. People do not count. */
    [[nodiscard]] bool fitsIn(const VehiclePose &pose, const Entity &ignored) const;

    [[nodiscard]] VehiclePose poseOf(const Vehicle &vehicle) const;
    [[nodiscard]] VehiclePose poseAt(const Vec3 &position, const Vec3 &forward, const Vec3 &right) const;

    /* Where the game wants such a vehicle for it to stand like that. */
    [[nodiscard]] Vec3 positionIn(const VehiclePose &pose) const;

  private:
    explicit VehicleSize(const Bounds &bounds);

    [[nodiscard]] Vec3 toBottom(const VehiclePose &pose) const;

    float halfLength_ = 0.0F;
    float halfWidth_ = 0.0F;
    float height_ = 0.0F;
    Vec3 bottom_; /* the middle of its lower side, along its own axes */
};

/* Whether the middle of a vehicle is there, other than these two. A large one may be around all rays. */
bool isVehicleIn(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored, const Entity &other = {});

/* The ground close to a place, also when that is a bit below it. Returns false when there is none. */
bool findGround(const Vec3 &place, const Entity &ignored, Vec3 &ground);

/* Turns a pose so that all wheels are on the ground there. Returns false where some of it has none. `bump` is by how
 * many metres the ground is not flat below it, such as on steps. */
bool lieOnGround(VehiclePose &pose, const VehicleSize &size, const Entity &ignored, float &bump);

/* Room for a vehicle in place of another one, which is ignored: right there, or else a bit beside, before or behind it.
 * On the ground it is somewhere with ground below all of it. Changes the pose of the old one to that of the new one. */
bool findRoomInPlaceOf(const Vehicle &old, const VehicleSize &oldSize, const VehicleSize &size, bool onGround,
                       VehiclePose &pose);

/* Room to leave a vehicle behind where another one will be, rather at the side of the road. Without
 * any the pose is the one straight behind, and this returns false. */
bool findRoomBehind(const Vehicle &vehicle, const VehiclePose &ahead, const VehicleSize &aheadSize,
                    const VehicleSize &size, bool onGround, VehiclePose &pose);

/* The nearest place where a vehicle can stand: the wished one if nothing is in the way there, or one within 25 m or so.
 * It is not on top of who stands at `from`, and there is no wall in between. Returns false when there is none. */
bool findRoomNear(const Vec3 &wish, const Vec3 &forward, const Vec3 &from, const VehicleSize &size,
                  const Entity &ignored, VehiclePose &pose);

/* Makes a vehicle that is close by stand like that. */
void putVehicle(const Vehicle &vehicle, const VehicleSize &size, const VehiclePose &pose, bool onGround);

inline constexpr auto vehicleRoomNeeds =
    listOf<rayNeeds, natives::entityMove, Entity::turnNeeds, natives::vehicleOnGround>;

} // namespace ol
