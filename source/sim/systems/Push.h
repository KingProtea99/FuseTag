#pragma once

#include "sim/World.h"

namespace fusetag {

void addDecorStatue(World& world, const Vec3& feet, u32 look); // loadScene: a StatueSpot object becomes a movable statue
void updatePush(World& world);   // a tap of the primary button with nothing to interact with pushes whoever is in front (survivors)
void moveDecor(World& world);    // decoration statues: damped like standing statues, before the physics step
void senseDecor(World& world);   // decoration statues: position and velocity after the physics step

} // namespace fusetag
