#include "ol/model.hpp"

#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr uint32_t noModel = 0x3fffff;

/* The list of models is a hash table. */
struct ModelBucket {
    uint32_t unknown1;
    uint32_t count;
    uintptr_t models;
    uint8_t unknown2[8];
    uintptr_t places;
    uint32_t unknown3;
    uint32_t removedCount;
    uintptr_t removed;
    uint8_t unknown4[0x28];
};

static_assert(offsetof(ModelBucket, places) == 0x18, "the list of models must match the game");
static_assert(sizeof(ModelBucket) == 0x58, "the list of models must match the game");

/* What the places are in. */
struct ModelList {
    uintptr_t start;
    uint32_t stride;
    uint32_t room;
};

/* Whether a list of places has this one. */
bool isListed(uintptr_t places, uint32_t count, uint32_t place) {
    for (uint32_t i = 0; places && i < count; i++) {
        if ((memory::read<uint32_t>(places + (i * sizeof place)) & noModel) == place) {
            return true;
        }
    }
    return false;
}

} // namespace

void requestModel(uint64_t model) {
    natives::modelRequest.call(model, 0);
}

bool isModelLoaded(uint64_t model) {
    return natives::modelLoaded.call<bool>(model);
}

void releaseModel(uint64_t model) {
    natives::modelRelease.call(model, 0);
}

uint32_t detail::modelPlace(uint64_t model) {
    const uintptr_t table = addresses::modelTable.get();
    const auto buckets = memory::read<uint32_t>(table);
    if (buckets == 0) {
        return 0;
    }
    const auto bucket = memory::read<ModelBucket>(table + 4 + ((model % buckets) * sizeof(ModelBucket)));
    for (uint32_t i = 0; i < bucket.count; i++) {
        if (memory::read<uint64_t>(bucket.models + (i * sizeof model)) != model) {
            continue;
        }
        const uint32_t place = memory::read<uint32_t>(bucket.places + (i * sizeof place)) & noModel;
        if (place != noModel) {
            return isListed(bucket.removed, bucket.removedCount, place) ? 0 : place;
        }
    }
    return 0;
}

uintptr_t modelInfo(uint64_t model) {
    const uint32_t place = areKnown(needs<modelInfoNeeds>) ? detail::modelPlace(model) : 0;
    const auto list = memory::read<ModelList>(addresses::modelList.get());
    return place != 0 && place < list.room ? memory::readPointer(list.start + (uintptr_t{place} * list.stride)) : 0;
}

} // namespace ol
