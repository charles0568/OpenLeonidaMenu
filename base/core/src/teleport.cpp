#include "core/teleport.hpp"

#include "core/landing.hpp"
#include "core/rig.hpp"
#include "ol/angle.hpp"
#include "ol/feedback.hpp"
#include "ol/game.hpp"
#include "ol/motion.hpp"
#include "ol/player.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr float sceneRadius = 20.0F;
constexpr float sky = 1000.0F;       /* above everything, to look for the ground */
constexpr float highAbove = 100.0F;  /* no ground to wait for */
constexpr float aboveGround = 1.0F;  /* the middle of a person */
constexpr float floorReach = 3.0F;   /* how far below the position a floor may be */
constexpr float overFeet = 1.0F;     /* above the position, to find a floor that is a bit higher */
constexpr uint32_t firstLook = 15;   /* frames, so that results from before do not count */
constexpr uint32_t mostFrames = 180; /* for the world to load */
constexpr uint32_t mostFloorFrames = 300;

/* The world only loads near the height that is asked for. While there is no ground, look for it at these too. */
constexpr float lowestGround = -100.0F;
constexpr float otherHeights[] = {200.0F, 400.0F, 0.0F};
constexpr uint32_t framesPerHeight = mostFloorFrames / (count(otherHeights) + 1);

/* A ray does not meet water, which also goes on under the ground. */
bool meetsWorld(const Vec3 &from, const Vec3 &to, RayEnd &end) {
    return castRay(from, to, RayKind::World, Player::current(), end) && end.hit;
}

bool isUnderSolid(const Vec3 &place, RayEnd &top) {
    return place.z < sky && meetsWorld({.x = place.x, .y = place.y, .z = sky}, place, top);
}

bool isAboveSolid(const Vec3 &place, RayEnd &ground) {
    return meetsWorld(place, place - Vec3{.z = sky}, ground);
}

bool isUnderWater(const Vec3 &place) {
    float surface = 0.0F;
    RayEnd top;
    return surfaceBelow({.x = place.x, .y = place.y, .z = sky}, surface) && surface > place.z &&
           !isUnderSolid(place, top);
}

/* For a place in the ground. `top` is the highest thing above it, such as a bridge over a hill. */
bool lowestFloorAbove(const Vec3 &place, float top, float &height) {
    constexpr float step = 2.0F; /* less than a storey */
    Vec3 from = place;
    while (from.z < top) {
        from.z += step;
        if (surfaceBelow(from, height) && height > place.z) {
            from.z = height + overFeet; /* the floor of a house may be just above the ground */
            return surfaceBelow(from, height);
        }
    }
    return false;
}

/* Holds the player still while the world loads, and lets go at the target. */
class Teleport {
  public:
    bool start(const Vec3 &target, Arrival arrival) {
        const Player player = Player::current();
        const Vehicle vehicle = player.vehicle();
        if (isRunning_ || !player.handle()) {
            return false;
        }
        vehicle_ = vehicle.handle() && standsOnWheels(static_cast<VehicleModel>(vehicle.model())) ? vehicle : Vehicle();
        moved_ = vehicle.handle() ? Entity(vehicle) : Entity(player);
        origin_ = moved_.position();
        forward_ = moved_.forward();
        target_ = target;
        arrival_ = arrival;
        started_ = pacedFrames();
        isRunning_ = true;
        if (arrival == Arrival::Level) {
            lookAtStart();
        }
        fallGuard_.stop();
        rig_.start(vehicle);
        isLettingGo_ = rig_.isLettingGo();
        if (!isLettingGo_) {
            begin();
        }
        return true;
    }

    bool startBack() { return hasLast_ && start(last_, Arrival::Exact); }

    void update() {
        const uint32_t waited = pacedFrames() - started_;
        if (fallGuard_.update()) {
            rig_.follow();
        }
        rig_.update();
        if (isRunning_ && isLettingGo_) {
            waitForRig(waited);
            return;
        }
        if (!isRunning_ || waited < firstLook) {
            return;
        }
        if (isLooking_) {
            lookForRoom();
        } else if (arrival_ == Arrival::Nearby && vehicle_ && areKnown(needs<rayNeeds>)) {
            waitForStreet(waited);
        } else if (arrival_ == Arrival::OnFloor) {
            waitForFloor(waited);
        } else if (arrival_ == Arrival::Level) {
            waitForLevel(waited);
        } else {
            waitForGround(waited);
        }
    }

    void reset() {
        isRunning_ = false;
        hasLast_ = false;
        fallGuard_.stop();
        rig_ = {};
    }

    void stop() {
        if (isRunning_) {
            target_ = origin_;
            finish();
            rig_.land();
        }
    }

    [[nodiscard]] bool isRunning() const { return isRunning_; }

    /* A frozen player still falls on firmware 14.42, and some seconds of that kill. */
    void stopFall() const {
        if (isRunning_ && natives::entitySetVelocity.isKnown()) {
            moved_.setVelocity({});
            rig_.stopFall();
        }
    }

  private:
    void begin() {
        isLettingGo_ = false;
        started_ = pacedFrames();
        groundSince_ = 0;
        isLooking_ = false;
        heightsTried_ = 0;
        moved_.setFrozen(true);
        rig_.hold();
        if (arrival_ == Arrival::Ground && target_.z < lowestGround) {
            target_.z = 0.0F;
        }
        load(target_.z);
        if (arrival_ == Arrival::OnFloor) {
            place();
        }
    }

    /* A frozen vehicle may never let go of its trailer. */
    void waitForRig(uint32_t waited) {
        constexpr uint32_t longest = 15;
        if (!rig_.isLettingGo() || waited > longest) {
            begin();
        }
    }

    /* Below the place itself, as a roof above it or the sea may load before the ground. */
    void waitForStreet(uint32_t waited) {
        constexpr Vec3 above = {.z = 0.5F};
        constexpr Vec3 below = {.z = 3.5F};
        constexpr uint32_t framesForWalls = 10; /* they may load after the ground */
        RayEnd ground;
        if (!castRay(target_ + above, target_ - below, RayKind::World, vehicle_, ground) || !ground.hit) {
            groundSince_ = waited;
            if (waited > mostFrames) {
                arrive();
            }
        } else if (waited - groundSince_ >= framesForWalls) {
            startLooking(ground.position);
        }
    }

    [[nodiscard]] LandingWish wishFor(const Vec3 &place) const {
        return {.size = VehicleSize(vehicle_), .ignored = vehicle_, .place = place, .forward = forward_, .from = place};
    }

    void startLooking(const Vec3 &ground) {
        constexpr Vec3 overTheKerb = {.z = 0.7F};
        LandingWish wish = wishFor(ground);
        wish.from += overTheKerb;
        search_.start(wish);
        isLooking_ = true;
        lookForRoom();
    }

    void lookForRoom() {
        const LandingSearch::Result result = search_.update();
        if (result == LandingSearch::Result::Looking) {
            return;
        }
        if (result == LandingSearch::Result::Nothing) {
            arrive();
            return;
        }
        constexpr Vec3 above = {.z = 0.3F};
        const VehiclePose &pose = search_.pose();
        target_ = search_.size().positionIn(pose) + above;
        forward_ = pose.forward;
        arrive(&pose);
    }

    void arriveUnlessBlocked() {
        if (LandingWish wish = wishFor(target_); vehicle_ && isBlocked(wish)) {
            startLooking(wish.place);
        } else {
            arrive();
        }
    }

    void waitForFloor(uint32_t waited) {
        float height = 0.0F;
        if (surfaceBelow(target_, height) && height > target_.z - floorReach) {
            arrive();
        } else if (waited > mostFloorFrames) {
            goBack();
        }
    }

    void lookAtStart() {
        const Vec3 above = origin_ + Vec3{.z = overFeet};
        float surface = 0.0F;
        RayEnd ground;
        const bool hasSurface = surfaceBelow(above, surface);
        clearance_ = origin_.z - surface;
        isOnFloor_ = hasSurface && clearance_ < floorReach && !isUnderWater(above);
        wasAboveSolid_ = isAboveSolid(above, ground);
    }

    void waitForLevel(uint32_t waited) {
        constexpr uint32_t framesForFloor = 10; /* what is above it may load later */
        constexpr uint32_t framesForRest = 30;  /* a floor at this height may still load */
        const Vec3 above = target_ + Vec3{.z = overFeet};
        RayEnd ground;
        RayEnd top;
        const bool hasGround = isAboveSolid(above, ground);
        if (!hasGround && !isUnderSolid(above, top)) {
            groundSince_ = waited;
            waitForSolid(waited);
            return;
        }
        const bool isLevel = hasGround && ground.position.z > target_.z - floorReach;
        if (waited - groundSince_ < (isLevel ? framesForFloor : framesForRest)) {
            return;
        }
        float floor = ground.position.z;
        if (!hasGround && !lowestFloorAbove(above, top.position.z, floor)) {
            lookElsewhere(waited);
            return;
        }
        float surface = floor;
        if (isOnFloor_) {
            if (hasGround) {
                surfaceBelow(above, surface);
            }
            target_.z = surface + clearance_;
        }
        if (target_.z < floor + aboveGround) {
            target_.z = floor + aboveGround;
        }
        arriveUnlessBlocked();
    }

    /* There may be none, such as on the sea or high in the air. */
    void waitForSolid(uint32_t waited) {
        constexpr uint32_t framesWithoutSolid = 60; /* where the start had none either */
        const uint32_t longest = wasAboveSolid_ ? mostFrames : framesWithoutSolid;
        float surface = 0.0F;
        if (waited <= longest || (isOnFloor_ && !surfaceBelow(target_ + Vec3{.z = overFeet}, surface))) {
            lookElsewhere(waited);
            return;
        }
        if (isOnFloor_) {
            target_.z = surface + clearance_;
        }
        arrive();
    }

    void waitForGround(uint32_t waited) {
        float height = 0.0F;
        if (surfaceBelow({.x = target_.x, .y = target_.y, .z = sky}, height)) {
            if (arrival_ == Arrival::Ground) {
                target_.z = height + aboveGround;
            }
            arriveUnlessBlocked();
        } else if (arrival_ == Arrival::Ground) {
            lookElsewhere(waited);
        } else if (waited > mostFrames || target_.z > origin_.z + highAbove) {
            arriveUnlessBlocked();
        }
    }

    void lookElsewhere(uint32_t waited) {
        if (waited > mostFloorFrames) {
            goBack();
        } else if (heightsTried_ < count(otherHeights) &&
                   waited >= framesPerHeight * static_cast<uint32_t>(heightsTried_ + 1)) {
            load(List<const float>(otherHeights)[heightsTried_++]);
        }
    }

    void load(float height) const {
        const Vec3 place = {.x = target_.x, .y = target_.y, .z = height};
        natives::sceneFocus.call(place, 0, 0);
        natives::sceneLoad.call(place, sceneRadius, 1);
    }

    /* The game ties a person who stands still to what is below them, and would move them back onto it. */
    void loosen() const {
        if (natives::entityDetach.isKnown() && moved_ == Entity(Player::current())) {
            natives::entityDetach.call(moved_, true, true);
        }
    }

    void place() const {
        loosen();
        natives::entitySetPosition.call(moved_, target_, headingOf(forward_.x, forward_.y), 0, 0, 0, 0);
    }

    /* With a pose for a vehicle that stands on the ground. */
    void arrive(const VehiclePose *pose = nullptr) {
        last_ = origin_;
        hasLast_ = true;
        finish();
        if (pose) {
            putVehicle(vehicle_, search_.size(), *pose, true);
        }
        rig_.land();
        fallGuard_.start(vehicle_, target_);
    }

    void goBack() {
        target_ = origin_;
        finish();
        rig_.land();
        showProblem("There is nothing to stand on there.");
    }

    void finish() {
        place();
        stopFall();
        moved_.setFrozen(false);
        natives::sceneStop.call();
        natives::focusClear.call();
        isRunning_ = false;
    }

    bool isRunning_ = false;
    bool hasLast_ = false;
    bool isLettingGo_ = false; /* of what the vehicle tows */
    bool isLooking_ = false;   /* for room */
    Arrival arrival_ = Arrival::Exact;
    uint32_t started_ = 0;
    uint32_t groundSince_ = 0; /* frames after the start */
    int32_t heightsTried_ = 0;
    float clearance_ = 0.0F; /* at the start: metres above the floor or the water */
    bool isOnFloor_ = false; /* at the start, or on the water */
    bool wasAboveSolid_ = false;
    Entity moved_;    /* the player or their vehicle */
    Vehicle vehicle_; /* empty when it needs no room */
    Vec3 forward_;
    Vec3 origin_;
    Vec3 target_;
    Vec3 last_; /* where the last one that arrived started */
    LandingSearch search_;
    Rig rig_;
    FallGuard fallGuard_;
};

Teleport teleporter;

} // namespace

bool Player::teleport(const Vec3 &position, Arrival arrival) {
    return teleporter.start(position, arrival);
}

bool Player::teleportBack() {
    return teleporter.startBack();
}

bool Player::isTeleporting() {
    return teleporter.isRunning();
}

void updateTeleport() {
    teleporter.stopFall();
    teleporter.update();
}

void resetTeleport() {
    teleporter.reset();
}

void stopTeleport() {
    teleporter.stop();
}

} // namespace ol
