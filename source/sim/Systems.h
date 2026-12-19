#pragma once

#include "sim/World.h"

#include "mealkit/sim/Commands.h"

// sim/ system functions. World::step() calls them directly in a fixed order (World.cpp).
// When systems need to notify each other, they call functions directly. New systems go in their own file and are declared here.
namespace fusetag {

// Players.cpp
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

// Rules.cpp
void runRules(World& world);      // composed systems and flow rows: rule zones and timers → players' speed
void resetRules(World& world);    // round start: effects cleared, zones empty again
f32 ruleSpeed(const WorldState& state, u32 slot); // speed multiplier of the active rule effects (1 = none)

// Attack.cpp
void updateAttacks(World& world);              // taggers' swings and lunges; a hit worsens the survivor's state
void hitSurvivor(World& world, u32 tagger, u32 survivor); // one hit (also the debug cheat)

// Health.cpp
void updateHealth(World& world);   // recovery timers: downed → vulnerable → healthy (Second Wind: faster)
void setHealth(World& world, u32 slot, Health health); // state change with its timer, ghost body and events
void cancelAction(World& world, u32 slot); // stops a hold interaction (StirStop, GrabCancel ...)

// Cauldrons.cpp
void updateCauldrons(World& world);         // stirring, timing checks, tagger kicks; done at brewTime → gates powered
void stopStirring(World& world, u32 slot);  // the cauldron is free again (called by cancelAction)

// Exits.cpp
void placeGates(World& world);              // round start: gates closed (wall bodies), no power, a hatch spot picked
void powerGates(World& world);              // the needed cauldrons are done
void updateExits(World& world);             // gate opening, escapes through open gates and the hatch, the collapse
void stopOpening(World& world, u32 slot);   // the gate is free again (called by cancelAction)

// Crows.cpp
void updateCrows(World& world);             // idle survivors draw crows; stage 3 shows them to taggers (the game.crows system)
void clearCrows(WorldState& state, u32 slot);     // idle time and stage to 0 (roles swapped)
void resetCrows(WorldState& state, u32 slot);     // everything back to the defaults (a new round)

// Escape.cpp
void escape(World& world, u32 slot);        // out through a gate or the hatch: role escaped, statue look choice starts
void updateStatues(World& world);           // the choice times out → the first look
void chooseStatue(World& world, u32 slot, u32 choice); // confirmed command from the escaped player (0..2)

// Windows.cpp
void updateWindows(World& world);          // start vaults, move vaulting bodies along the script
void finishScriptedMove(World& world, u32 slot); // a vault or barrier pass ends at its destination (also when cut short)
f32 windowSide(const WindowSpot& w, const Vec3& p); // which side of the window a point is on (sign)

// Barriers.cpp
void updateBarriers(World& world);         // raise (stuns taggers there), pass through, break
f32 barrierSide(const BarrierSpot& b, const Vec3& p);

mealkit::physics::BodyId staticBox(World& world, const Vec3& center, const Vec3& halfExtents); // World.cpp

// Info.cpp
void updateInfo(World& world);   // who runs, footprints left and fading, exhaustion running down (not while running)
void exhaust(World& world, u32 slot); // an exhaustion perk was used
void perkBoost(World& world, u32 slot, PerkEffect effect); // a speed-boost perk (Trickster) triggers if the slot has it (and isn't exhausted)
bool hasteTick(const World& world, u32 slot);              // Last Breath: this tick the slot's work takes one extra step
// A loud noise notification at `at` (taggers see it through walls for noiseLife; bots hear it). Survivors only: a tagger's noise isn't news
void loudNoise(World& world, u32 slot, const Vec3& at);

// Perks.cpp
void updatePerks(World& world);  // Dash, Shadow Step, Dead Hard (Breakfall in sensePawns, Leap in Windows, the rest where they act)
void perkUsed(World& world, u32 slot, PerkEffect effect); // counts it and tells the view
void startedRunning(World& world, u32 slot);              // Dash (from updateInfo)
void landed(World& world, u32 slot, f32 fallSpeed);       // Breakfall
f32 perkSpeed(const World& world, u32 slot);              // speed multiplier from perks (boost, Shadow Step while crouched)

// Push.cpp
void addDecorStatue(World& world, const Vec3& feet, u32 look); // loadScene: a StatueSpot object becomes a movable statue
void updatePush(World& world);   // a tap of the primary button with nothing to interact with pushes whoever is in front (survivors)
void moveDecor(World& world);    // decoration statues: damped like standing statues, before the physics step
void senseDecor(World& world);   // decoration statues: position and velocity after the physics step

// Abilities.cpp
void updateAbilities(World& world); // ability button → the set's ability; firewalls, frost fields and vines over time
bool wading(const World& world, Vec3 center);             // a body with its capsule centre here stands in water (Water areas)
f32 frostSlow(const WorldState& state, u32 slot);          // survivors' speed multiplier inside frost fields

// Tag.cpp
void updateGrabs(World& world);           // taggers holding interact next to a downed survivor → swap
void swapRoles(World& world, u32 tagger, u32 survivor); // the survivor becomes a tagger and the tagger a healthy survivor

// Match.cpp
matchflow::MatchRules matchRules(const Tuning& tuning); // tuning → flow rules (World::reset, setTuning)
void resetRound(World& world);         // before a round: everyone a healthy survivor
void startMatch(World& world);         // match start: waiting/countdown (World::reset)
void updateMatch(World& world);        // phase changes (at the start of step, after commands)
void checkMatchEnd(World& world);      // no survivors left or time up → results; endgame shortening
bool matchPlaying(const World& world); // in play (input only then)

// Bots.cpp
mealkit::sim::MoveIntent botIntent(World& world, u32 slot, const Pawn& pawn, u32& pathBudget);

// Commands.cpp
void applyCommands(World& world, const mealkit::session::TickInputs& inputs); // confirmed commands (at the start of step)

// Interaction queries (what the buttons would start right now; Interact.cpp joins them for the prompts). Each one is the same selection the
// system makes when its button is held, so a prompt is never shown for something that wouldn't happen. kNoSlot = nothing.
u32 grabQuery(const World& world, u32 slot);                         // Tag.cpp: the downed survivor (slot)
u32 vaultQuery(const World& world, u32 slot);                        // Windows.cpp: the window
u32 barrierQuery(const World& world, u32 slot, bool& pass);          // Barriers.cpp: the barrier (pass = through a raised one, else raise or break)
u32 cauldronQuery(const World& world, u32 slot, u32& mode);          // Cauldrons.cpp: the cauldron; mode 1 stir, 2 kick, 4 locked
u32 gateQuery(const World& world, u32 slot);                         // Exits.cpp: the gate a survivor would open
bool hatchQuery(const World& world, u32 slot);                       // Exits.cpp: the open hatch is in reach

// Shared helpers
inline f32 flatDistance2(const Vec3& a, const Vec3& b) {
    const f32 dx = a.x - b.x, dz = a.z - b.z;
    return dx * dx + dz * dz;
}
// On the same floor as a point at floor height y: within attackHeight of the pawn's feet (multi-floor maps: nothing is used
// through a ceiling or a roof)
inline bool sameFloor(const World& world, const Pawn& pawn, f32 floorY) {
    const f32 dy = floorY - (pawn.position.y - pawn.mover.halfHeight);
    return dy <= world.tuning.attackHeight && -dy <= world.tuning.attackHeight;
}
inline bool sameFloor(const World& world, const Pawn& a, const Pawn& b) { return sameFloor(world, a, b.position.y - b.mover.halfHeight); }
inline Vec3 pawnAt(const WorldState& s, u32 slot) { // position of a slot's character (origin without one)
    const Pawn* p = playerPawn(s, slot);
    return p ? p->position : Vec3{};
}

} // namespace fusetag
