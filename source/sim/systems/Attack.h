#pragma once

#include "sim/World.h"

namespace fusetag {

void updateAttacks(World& world);              // taggers' swings and lunges; a hit worsens the survivor's state
void hitSurvivor(World& world, u32 tagger, u32 survivor); // one hit (also the debug cheat)

} // namespace fusetag
