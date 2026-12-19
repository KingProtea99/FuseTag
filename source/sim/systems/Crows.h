#pragma once

#include "sim/World.h"

namespace fusetag {

void updateCrows(World& world);             // idle survivors draw crows; stage 3 shows them to taggers (the game.crows system)
void clearCrows(WorldState& state, u32 slot);     // idle time and stage to 0 (roles swapped)
void resetCrows(WorldState& state, u32 slot);     // everything back to the defaults (a new round)

} // namespace fusetag
