#pragma once

#include "ol/vehicle_room.hpp"

/* Where a vehicle comes down after a teleport, or when it is new. */

namespace ol {

/* Whether it needs room: a boat or a train stays where it is put. */
bool standsOnWheels(VehicleModel model);

/* Where a vehicle should come down. */
struct LandingWish {
    VehicleSize size;
    Entity ignored; /* is never in the way */
    Vec3 place;
    Vec3 forward;
    Vec3 from;                    /* no wall may be between this and the vehicle */
    bool isSomebodyThere = false; /* at `from`, who needs room as well */
};

/* Whether something solid is where the vehicle would be. In that case the place is moved down to the ground. */
bool isBlocked(LandingWish &wish);

/* Looks for the nearest place where a vehicle can stand, a few places in every frame. A place in the open is better
 * than one under a low roof. */
class LandingSearch {
  public:
    enum class Result : uint8_t { Looking, Found, Nothing };

    /* The place is on the ground. */
    void start(const LandingWish &wish);
    Result update();

    [[nodiscard]] const VehicleSize &size() const { return wish_.size; }
    [[nodiscard]] const VehiclePose &pose() const { return pose_; } /* once it is found */

  private:
    [[nodiscard]] bool findSpot(int32_t number, Vec3 &spot) const;
    [[nodiscard]] bool fitsAt(const Vec3 &spot, VehiclePose &pose) const;

    LandingWish wish_;
    VehiclePose pose_;
    int32_t next_ = 0;
    bool hasCovered_ = false; /* the pose is under a roof */
};

/* The ground may load only after a vehicle has fallen through it. This puts it back up, for some seconds and while the
 * player is in it. */
class FallGuard {
  public:
    void start(const Vehicle &vehicle, const Vec3 &place);
    void stop() { vehicle_ = {}; }

    /* Call it every frame. Returns true when it has just put the vehicle back up. */
    bool update();

  private:
    Vehicle vehicle_;
    Vec3 place_;
    uint32_t since_ = 0; /* a paced frame */
};

} // namespace ol
