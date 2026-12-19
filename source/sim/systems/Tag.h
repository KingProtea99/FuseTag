#pragma once

#include "sim/World.h"

namespace fusetag {

void updateGrabs(World& world);           // taggers holding interact next to a downed survivor → swap
void swapRoles(World& world, u32 tagger, u32 survivor); // the survivor becomes a tagger and the tagger a healthy survivor
u32 grabQuery(const World& world, u32 slot);                         // Tag.cpp: the downed survivor (slot)

} // namespace fusetag
