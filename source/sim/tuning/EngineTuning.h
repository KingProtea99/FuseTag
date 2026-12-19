#pragma once

#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// The engine's own tuning structs, kept at the top level of Tuning (keys move.* and nav.*)
template <>
const mealkit::sim::MoveTuning& tuningOf<mealkit::sim::MoveTuning>(const World& world);
template <>
const mealkit::sim::NavBakeSettings& tuningOf<mealkit::sim::NavBakeSettings>(const World& world);

} // namespace fusetag
