#pragma once

#include "sim/World.h"

namespace fusetag {

mealkit::physics::BodyId staticBox(World& world, const Vec3& center, const Vec3& halfExtents); // World.cpp

} // namespace fusetag
