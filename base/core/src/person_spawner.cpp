#include "core/spawn_abi.hpp"
#include "ol/person.hpp"

#include "core/spawn.hpp"
#include "ol/game.hpp"
#include "ol/memory.hpp"
#include "ol/model.hpp"

namespace ol {

namespace {

constexpr uint32_t waitFrames = 300;

using detail::PersonOptions;

using CreatePerson = uintptr_t(const PersonOptions *options);
using AddPerson = void(uintptr_t object, uint32_t room, bool, uintptr_t parent, int32_t, int32_t slot, bool, bool,
                       bool);

/* Makes one person at a time. */
class PersonSpawner {
  public:
    bool start(const PersonRequest &request, PersonReady ready) {
        if (step_ != Step::Idle) {
            return false;
        }
        request_ = request;
        ready_ = ready;
        step_ = Step::LoadingModel;
        started_ = pacedFrames();
        requestModel(request.model);
        return true;
    }

    void update() {
        if (step_ == Step::Idle) {
            return;
        }
        if (pacedFrames() - started_ > waitFrames) {
            finish(Person());
        } else if (step_ == Step::LoadingModel && isModelLoaded(request_.model)) {
            outfit_ = Outfit::startLoading(request_.model, 0);
            if (outfit_) {
                step_ = Step::LoadingOutfit;
            } else {
                finish(Person());
            }
        } else if (step_ == Step::LoadingOutfit && outfit_.isLoaded()) {
            finish(create());
        }
    }

    void reset() { step_ = Step::Idle; }

    [[nodiscard]] bool isBusy() const { return step_ != Step::Idle; }

    void stop() {
        if (step_ != Step::Idle) {
            release();
        }
    }

  private:
    enum class Step : uint8_t { Idle, LoadingModel, LoadingOutfit };

    [[nodiscard]] Person create() const;

    void release() {
        if (step_ == Step::LoadingOutfit) {
            outfit_.release();
        }
        releaseModel(request_.model);
        step_ = Step::Idle;
    }

    void finish(const Person &person) {
        release();
        rememberMade(person);
        ready_(person);
    }

    Step step_ = Step::Idle;
    uint32_t started_ = 0;
    PersonRequest request_ = {};
    Outfit outfit_;
    PersonReady ready_ = nullptr;
};

Person PersonSpawner::create() const {
    alignas(32) static PersonOptions options;
    auto *const make = addresses::personCreate.function<CreatePerson>();
    auto *const add = addresses::personAdd.function<AddPerson>();
    const uint32_t model = detail::modelPlace(request_.model);
    if (!make || !add || model == 0) {
        return {};
    }
    const Vec3 &forward = request_.forward;
    const Vec3 &position = request_.position;
    options = {
        .unknown1 = 1,
        .origin = 7,
        .unknown2 = 6,
        .model = model,
        .right = {forward.y, -forward.x},
        .forward = {forward.x, forward.y},
        .up = {0.0F, 0.0F, 1.0F},
        .position = {position.x, position.y, position.z},
        .outfit = {static_cast<uint32_t>(outfit_.id), static_cast<uint32_t>(outfit_.id >> 32U), outfit_.variant},
        .unknown5 = {1},
        .unknown7 = {1},
        .unknown9 = 0xdffffffff,
        .unknown11 = 16,
        .unknown13 = 0x1ffff,
        .unknown15 = 0xffffffff0001ffff,
        .unknown17 = {0x1ffff, 0, 0x1ffff, 0xffffffff},
    };
    const uintptr_t object = make(&options);
    if (!object) {
        return {};
    }
    add(object, memory::read<uint32_t>(addresses::outside.get()), false, 0, 0, -1, false, false, false);
    return Person(Entity::of(object).handle());
}

PersonSpawner spawner;

} // namespace

bool requestPerson(const PersonRequest &request, PersonReady ready) {
    return spawner.start(request, ready);
}

void updatePersonSpawning() {
    spawner.update();
}

bool isPersonSpawning() {
    return spawner.isBusy();
}

void resetPersonSpawning() {
    spawner.reset();
}

void stopPersonSpawning() {
    spawner.stop();
}

} // namespace ol
