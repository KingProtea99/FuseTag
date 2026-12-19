#pragma once

#include "sim/World.h"

namespace fusetag {

mealkit::sim::MoveIntent botIntent(World& world, u32 slot, const Pawn& pawn, u32& pathBudget);

} // namespace fusetag
