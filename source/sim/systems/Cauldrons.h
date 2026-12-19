#pragma once

#include "sim/World.h"

namespace fusetag {

void updateCauldrons(World& world);         // stirring, timing checks, tagger kicks; done at brewTime → gates powered
void stopStirring(World& world, u32 slot);  // the cauldron is free again (called by cancelAction)
u32 cauldronQuery(const World& world, u32 slot, u32& mode);          // Cauldrons.cpp: the cauldron; mode 1 stir, 2 kick, 4 locked

} // namespace fusetag
