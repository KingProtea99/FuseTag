#pragma once

#include "sim/World.h"

namespace fusetag {

void applyCommands(World& world, const mealkit::session::TickInputs& inputs); // confirmed commands (at the start of step)

} // namespace fusetag
