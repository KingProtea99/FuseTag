#pragma once

#include "sim/World.h"
#include "mealkit/sim/Commands.h"

namespace fusetag {

void respawnPawns(World& world);      // a new character for players in the round whose respawn wait has ended
void movePawns(World& world);         // input or bot brain → movement (role speeds, walk/crouch, lunge, crawl)
void removeFallenPawns(World& world); // below tuning.fallHeight: removed, respawn wait
void sensePawns(World& world);        // physics results → position, velocity, landing
void respawnAll(World& world);        // round start: everyone back to the spawn points
void setGhost(World& world, u32 slot, bool ghost); // a script moves it: no body; back: the body its state asks for (capsule or ragdoll)
void refreshBody(World& world, u32 slot);           // capsule ↔ limp ragdoll as the state asks (downed or knocked = ragdoll)
void knock(World& world, u32 slot, u32 ticks, const Vec3& impulse); // a survivor thrown over as a ragdoll for ticks (push, hit)
void setStatueBody(World& world, u32 slot);         // escaped: a new, light capsule (statueMass)
void setPresence(World& world, const mealkit::sim::Presence& presence); // connect/disconnect mid-match (engine command)

} // namespace fusetag
