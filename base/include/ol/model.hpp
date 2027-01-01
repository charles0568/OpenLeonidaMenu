#pragma once

#include "ol/native.hpp"

namespace ol {

/* A model must be loaded before the game can make something from it, which takes some frames: request it, wait
 * until it is loaded, make the thing, and release the model. */
void requestModel(uint64_t model);
bool isModelLoaded(uint64_t model);
void releaseModel(uint64_t model);

/* What the game knows about a model, also while it is not loaded: the place of that in its memory. 0 for a model that
 * it does not have. */
uintptr_t modelInfo(uint64_t model);

inline constexpr auto modelInfoNeeds = listOf<addresses::modelTable, addresses::modelList>;

namespace detail {

/* The place of a model in the game's list, or 0. */
uint32_t modelPlace(uint64_t model);

} // namespace detail

inline constexpr auto modelNeeds = listOf<natives::modelRequest, natives::modelLoaded, natives::modelRelease>;

} // namespace ol
