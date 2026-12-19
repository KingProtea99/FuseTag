#pragma once

#include "sim/World.h"

namespace fusetag {

void updateAbilities(World& world); // ability button → the set's ability; firewalls, frost fields and vines over time
bool wading(const World& world, Vec3 center);             // a body with its capsule centre here stands in water (Water areas)
f32 frostSlow(const WorldState& state, u32 slot);          // survivors' speed multiplier inside frost fields

} // namespace fusetag
