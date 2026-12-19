#pragma once

#include "sim/World.h"

// Lookups also used by the view side (read only)
namespace fusetag {

const Pawn* playerPawn(const WorldState& state, u32 slot); // nullptr while waiting to respawn
bool aliveInRound(const PlayerSlot& slot);                 // connected and not escaped
bool isTagger(const PlayerSlot& slot);
u32 crowStage(const WorldState& state, u32 slot);               // crows around a player: 0 = none, 3 = visible to taggers (sim/Crows.cpp)
bool isSurvivor(const PlayerSlot& slot);                   // connected survivor (any health)
bool botDriven(const World& world, u32 slot);              // a bot seat, or a player whose input asks for the bot AI
void warnUnreachable(World& world);                        // map check after the nav bake: logs places bots can't reach
u8 heldButtons(const World& world, u32 slot);              // this tick's buttons (the bot's own for bot-driven slots)
u32 survivorsLeft(const WorldState& state);                // connected survivors who haven't escaped
f32 recoverFraction(const World& world, u32 slot);         // 0..1 of the current recovery done (0 when healthy)
f32 actionFraction(const World& world, u32 slot);          // 0..1 of a hold in progress (stir: the cauldron's progress, gate: the gate's)
u32 cauldronsNeeded(const World& world);                   // cauldrons to brew for power (tuning, at most the map's)
u32 skillZoneTicks(const World& world, u32 slot); // how long a reverse check gives this stirrer to turn the other way (Steady Hands)
i32 stirInput(const World& world, u32 slot);     // this tick's stir turn (GameInput::stirTurn, or the bot's own)
bool stirTooFast(const World& world, u32 slot);  // circling faster than stirMaxRate (no progress)
bool stirTooSlow(const World& world, u32 slot);  // not circling the right way fast enough (no progress)
bool frozen(const WorldState& state, u32 slot);           // held (new tagger, statue choice) or stunned by a barrier
bool scripted(const PlayerSlot& slot);                     // vaulting or passing a barrier: the body follows a script
bool hasPerk(const World& world, u32 slot, PerkEffect effect); // the slot's perk of that kind is this one and works in its role
const PerkKind* perkOf(const World& world, u32 slot, PerkEffect effect); // that perk's row (nullptr if the slot doesn't have it working)
bool anyTaggerHas(const World& world, PerkEffect effect);  // some tagger has this tagger perk
f32 nearestTaggerDistance(const WorldState& state, u32 slot); // flat distance to the nearest tagger (a big number if none)
bool lineOfSight(const World& world, const Pawn& from, const Vec3& to); // nothing but characters between a pawn and a point (the HUD minimap and name tags)
bool inTerrorRadius(const World& world, u32 slot);         // a survivor within terrorRadius of a tagger (heartbeat)
f32 terrorFraction(const World& world, u32 slot);          // distance to the nearest tagger or decoy over its terror radius (Soft Step: smaller); < 1 inside
bool footprintVisibleTo(const World& world, const Footprint& f, u32 tagger); // Hunter's Eye stretches the life for that tagger

} // namespace fusetag
