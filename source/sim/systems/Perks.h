#pragma once

#include "sim/World.h"

namespace fusetag {

void updatePerks(World& world);  // Dash, Shadow Step, Dead Hard (Breakfall in sensePawns, Leap in Windows, the rest where they act)
void perkUsed(World& world, u32 slot, PerkEffect effect); // counts it and tells the view
void startedRunning(World& world, u32 slot);              // Dash (from updateInfo)
void landed(World& world, u32 slot, f32 fallSpeed);       // Breakfall
f32 perkSpeed(const World& world, u32 slot);              // speed multiplier from perks (boost, Shadow Step while crouched)

} // namespace fusetag
