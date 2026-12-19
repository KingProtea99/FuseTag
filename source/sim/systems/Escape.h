#pragma once

#include "sim/World.h"

namespace fusetag {

void escape(World& world, u32 slot);        // out through a gate or the hatch: role escaped, statue look choice starts
void updateStatues(World& world);           // the choice times out → the first look
void chooseStatue(World& world, u32 slot, u32 choice); // confirmed command from the escaped player (0..2)

} // namespace fusetag
