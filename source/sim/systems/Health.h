#pragma once

#include "sim/World.h"

namespace fusetag {

void updateHealth(World& world);   // recovery timers: downed → vulnerable → healthy (Second Wind: faster)
void setHealth(World& world, u32 slot, Health health); // state change with its timer, ghost body and events
void cancelAction(World& world, u32 slot); // stops a hold interaction (StirStop, GrabCancel ...)

} // namespace fusetag
