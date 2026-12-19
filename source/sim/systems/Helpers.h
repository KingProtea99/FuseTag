#pragma once

#include "sim/World.h"
#include "sim/Queries.h"
#include "sim/tuning/AttackTuning.h"

// Small helpers several systems share. A system file includes only the headers of the systems it calls (sim/systems/<Name>.h, one per .cpp), so editing one system's declarations doesn't recompile the rest. World::step() calls the systems directly in a fixed order (World.cpp).
namespace fusetag {

inline f32 flatDistance2(const Vec3& a, const Vec3& b) {
    const f32 dx = a.x - b.x, dz = a.z - b.z;
    return dx * dx + dz * dz;
}
// On the same floor as a point at floor height y: within attackHeight of the pawn's feet (multi-floor maps: nothing is used
// through a ceiling or a roof)
inline bool sameFloor(const World& world, const Pawn& pawn, f32 floorY) {
    const f32 dy = floorY - (pawn.position.y - pawn.mover.halfHeight);
    return dy <= tuningOf<AttackTuning>(world).attackHeight && -dy <= tuningOf<AttackTuning>(world).attackHeight;
}
inline bool sameFloor(const World& world, const Pawn& a, const Pawn& b) { return sameFloor(world, a, b.position.y - b.mover.halfHeight); }
inline Vec3 pawnAt(const WorldState& s, u32 slot) { // position of a slot's character (origin without one)
    const Pawn* p = playerPawn(s, slot);
    return p ? p->position : Vec3{};
}

} // namespace fusetag
