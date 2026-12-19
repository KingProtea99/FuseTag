#pragma once

#include "sim/World.h"

namespace fusetag {

void updateBarriers(World& world);         // raise (stuns taggers there), pass through, break
f32 barrierSide(const BarrierSpot& b, const Vec3& p);
u32 barrierQuery(const World& world, u32 slot, bool& pass);          // Barriers.cpp: the barrier (pass = through a raised one, else raise or break)

} // namespace fusetag
