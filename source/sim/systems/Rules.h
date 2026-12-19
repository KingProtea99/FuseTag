#pragma once

#include "sim/World.h"

namespace fusetag {

void runRules(World& world);      // composed systems and flow rows: rule zones and timers → players' speed
void resetRules(World& world);    // round start: effects cleared, zones empty again
f32 ruleSpeed(const WorldState& state, u32 slot); // speed multiplier of the active rule effects (1 = none)

} // namespace fusetag
