#include "core/landing.hpp"
#include "core/objects.hpp"
#include "core/spawn.hpp"
#include "core/spawn_abi.hpp"
#include "ol/angle.hpp"
#include "ol/game.hpp"
#include "ol/nearby.hpp"
#include "ol/player.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr uint32_t waitFrames = 300;
constexpr float shapeDistance = 3.0F;
constexpr Vec3 aboveGround = {.z = 1.0F}; /* so that a slope hides no part of it */
constexpr uint32_t mostSlots = mostVehicles;

using detail::VehicleOptions;

/* What the game answers. */
using Answer = detail::VehicleAnswer;

using CreateVehicle = int32_t(const VehicleOptions *options, const void *extras, Answer *answer);

/* Makes one vehicle at a time. The game does not say which one it made, so this looks for a new one of the model. */
class VehicleSpawner {
  public:
    bool start(const VehicleRequest &request, VehicleReady ready) {
        if (step_ != Step::Idle) {
            return false;
        }
        request_ = request;
        ready_ = ready;
        requestModel(model());
        goTo(Step::LoadingModel);
        return true;
    }

    void update() {
        fallGuard_.update();
        if (step_ == Step::Idle) {
            return;
        }
        if (pacedFrames() - started_ > waitFrames) {
            fail(step_ == Step::LoadingModel ? VehicleResult::NotLoaded : VehicleResult::Refused);
        } else if (step_ == Step::LoadingModel && isModelLoaded(model())) {
            choosePlace();
        } else if (step_ == Step::LookingForRoom) {
            lookForRoom();
        } else if (step_ == Step::Creating) {
            create();
        } else if (step_ == Step::WaitingForVehicle) {
            if (const Vehicle vehicle = findNew(); vehicle.handle()) {
                settle(vehicle);
                finish(vehicle, VehicleResult::Made);
            }
        }
    }

    void reset() {
        step_ = Step::Idle;
        fallGuard_.stop();
    }

    [[nodiscard]] bool isBusy() const { return step_ != Step::Idle; }

    void stop() {
        if (step_ != Step::Idle) {
            releaseModel(model());
            step_ = Step::Idle;
        }
    }

  private:
    enum class Step : uint8_t { Idle, LoadingModel, LookingForRoom, Creating, WaitingForVehicle };

    [[nodiscard]] uint64_t model() const { return static_cast<uint64_t>(request_.model); }

    void goTo(Step step) {
        step_ = step;
        started_ = pacedFrames();
    }

    void finish(const Vehicle &vehicle, VehicleResult result) {
        releaseModel(model());
        step_ = Step::Idle;
        rememberMade(vehicle);
        ready_(vehicle, result);
    }

    void fail(VehicleResult result) { finish({}, result); }

    void choosePlace() {
        const Player player = Player::current();
        const bool isSeen = request_.seenFrom.lengthSquared() > 0.0F;
        LandingWish wish = {
            .size = VehicleSize(request_.model),
            .ignored = player,
            .place = request_.position,
            .forward = request_.forward,
            .from = request_.seenFrom,
            .isSomebodyThere = isSeen,
        };
        hasNewPlace_ = false;
        if (request_.inTheAir || !standsOnWheels(request_.model) || !isBlocked(wish)) {
            goTo(Step::Creating);
            return;
        }
        if (!isSeen) {
            wish.from = wish.place + aboveGround;
        }
        search_.start(wish);
        goTo(Step::LookingForRoom);
        lookForRoom();
    }

    /* Without any room it appears where it was wanted. */
    void lookForRoom() {
        const LandingSearch::Result result = search_.update();
        if (result == LandingSearch::Result::Looking) {
            return;
        }
        if (result == LandingSearch::Result::Found) {
            hasNewPlace_ = true;
            request_.position = search_.pose().ground + aboveGround;
            request_.forward = search_.pose().forward;
        }
        goTo(Step::Creating);
    }

    void create();

    void settle(const Vehicle &vehicle) {
        vehicle.keep();
        if (!request_.inTheAir) {
            if (hasNewPlace_) {
                putVehicle(vehicle, search_.size(), search_.pose(), true);
            } else {
                vehicle.putOnGround();
            }
            fallGuard_.start(vehicle, request_.position);
        }
    }

    void rememberAll() {
        const EntityList vehicles(EntityKind::Vehicle);
        for (uint32_t slot = 0; slot < mostSlots; slot++) {
            before_[slot] = slot < vehicles.size() ? numberOf(vehicles.at(slot)) : 0;
        }
    }

    [[nodiscard]] Vehicle findNew() const {
        const EntityList vehicles(EntityKind::Vehicle);
        for (uint32_t slot = 0; slot < vehicles.size() && slot < mostSlots; slot++) {
            const uintptr_t object = vehicles.at(slot);
            if (object && numberOf(object) != before_[slot] && modelOf(object) == model()) {
                return Vehicle(Entity::of(object).handle());
            }
        }
        return {};
    }

    Step step_ = Step::Idle;
    bool hasNewPlace_ = false; /* from the search */
    uint32_t started_ = 0;
    VehicleRequest request_;
    VehicleReady ready_ = nullptr;
    LandingSearch search_;
    FallGuard fallGuard_;
    uint32_t before_[mostSlots] = {}; /* the number of the vehicle in each slot, or 0 */
};

void useLook(VehicleOptions &options, const VehicleVariant &look) {
    if (look.variant == 0) {
        return;
    }
    options.model = look.variant;
    options.isWholeVariant = look.detail == VehicleVariant::whole;
    options.isVariant = !options.isWholeVariant;
    if (options.isVariant && look.detail != 0) {
        options.detailCount = 1;
        options.details = &look.detail;
    }
}

void VehicleSpawner::create() {
    alignas(32) static VehicleOptions options;
    alignas(32) static uint8_t extras[0x60];
    auto *const make = addresses::vehicleCreate.function<CreateVehicle>();
    if (!make) {
        fail(VehicleResult::Refused);
        return;
    }
    __builtin_memset(extras, 0, sizeof extras);
    options = {
        .model = model(),
        .unknown2 = -1,
        .position = {request_.position.x, request_.position.y, request_.position.z},
        .heading = headingOf(request_.forward.x, request_.forward.y),
        .unknown5 = 1,
        .unknown7 = 1,
        .shapeDistance = shapeDistance,
    };
    useLook(options, request_.look);
    rememberAll();
    Answer answer = Answer::None;
    const int32_t number = make(&options, extras, &answer);
    if (answer == Answer::Busy) {
        return; /* again in the next frame */
    }
    if (number != -1 && answer == Answer::Queued) {
        goTo(Step::WaitingForVehicle);
    } else {
        fail(VehicleResult::Refused);
    }
}

VehicleSpawner spawner;

} // namespace

bool requestVehicle(const VehicleRequest &request, VehicleReady ready) {
    return spawner.start(request, ready);
}

void updateVehicleSpawning() {
    spawner.update();
}

bool isSpawning() {
    return isPersonSpawning() || isPropSpawning() || isVehicleSpawning();
}

bool isVehicleSpawning() {
    return spawner.isBusy();
}

void resetVehicleSpawning() {
    spawner.reset();
}

void stopVehicleSpawning() {
    spawner.stop();
}

} // namespace ol
