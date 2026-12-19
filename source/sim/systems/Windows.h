#pragma once

#include "sim/World.h"

namespace fusetag {

void updateWindows(World& world);          // start vaults, move vaulting bodies along the script
void finishScriptedMove(World& world, u32 slot); // a vault or barrier pass ends at its destination (also when cut short)
f32 windowSide(const WindowSpot& w, const Vec3& p); // which side of the window a point is on (sign)
u32 vaultQuery(const World& world, u32 slot);                        // Windows.cpp: the window

} // namespace fusetag
