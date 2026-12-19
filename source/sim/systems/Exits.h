#pragma once

#include "sim/World.h"

namespace fusetag {

void placeGates(World& world);              // round start: gates closed (wall bodies), no power, a hatch spot picked
void powerGates(World& world);              // the needed cauldrons are done
void updateExits(World& world);             // gate opening, escapes through open gates and the hatch, the collapse
void stopOpening(World& world, u32 slot);   // the gate is free again (called by cancelAction)
u32 gateQuery(const World& world, u32 slot);                         // Exits.cpp: the gate a survivor would open
bool hatchQuery(const World& world, u32 slot);                       // Exits.cpp: the open hatch is in reach

} // namespace fusetag
