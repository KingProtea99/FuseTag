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
void setGhost(World& world, u32 slot, bool ghost); // downed: the body goes (nobody is blocked); back up: a new capsule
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
void updateHealing(World& world);  // survivors holding interact next to an injured survivor
void updateHealth(World& world);   // recovery timers (faster while healed): downed → vulnerable → healthy
void setHealth(World& world, u32 slot, Health health); // state change with its timer, ghost body and events
void cancelAction(World& world, u32 slot); // stops a hold interaction (HealEnd / GrabCancel)

// Herbs.cpp
void updateGathering(World& world);         // herb sources (gather, refill) and dropped herbs (pick up, return)
void dropHerbs(World& world, u32 slot);     // a grabbed survivor drops what they carry
u32 herbSourceOf(const World& world, u32 herb); // the first source of a herb (kNoSlot if the map has none)

// Cauldrons.cpp
void updateCauldrons(World& world);         // stirring, timing checks, kicks; escape at stirTime
void stopStirring(World& world, u32 slot);  // the cauldron is free again (called by cancelAction)
u32 skillZoneTicks(const World& world, u32 slot); // the timing check's success zone for this stirrer (Steady Hands)

// Escape.cpp
void escape(World& world, u32 slot);        // stirTime reached: role escaped, statue look choice starts
void updateStatues(World& world);           // the choice times out → the first look
void chooseStatue(World& world, u32 slot, u32 choice); // confirmed command from the escaped player (0..2)

// Windows.cpp
void updateWindows(World& world);          // start vaults, move vaulting bodies along the script
void finishScriptedMove(World& world, u32 slot); // a vault or barrier pass ends at its destination (also when cut short)
f32 windowSide(const WindowSpot& w, const Vec3& p); // which side of the window a point is on (sign)

// Cabinets.cpp
void updateCabinets(World& world);         // enter, leave, open (a survivor inside → swap)
void leaveCabinet(World& world, u32 slot); // out in front of the door

// Barriers.cpp
void updateBarriers(World& world);         // raise (stuns taggers there), pass through, break
f32 barrierSide(const BarrierSpot& b, const Vec3& p);

mealkit::physics::BodyId staticBox(World& world, const Vec3& center, const Vec3& halfExtents);

// Info.cpp
void updateInfo(World& world);   // who runs, footprints left and fading, exhaustion running down (not while running)
void exhaust(World& world, u32 slot); // an exhaustion perk was used

// Perks.cpp
void updatePerks(World& world);  // Dash, Shadow Step, Dead Hard (Breakfall in sensePawns, Leap in Windows, the rest where they act)
void perkUsed(World& world, u32 slot, PerkEffect effect); // counts it and tells the view
void startedRunning(World& world, u32 slot);              // Dash (from updateInfo)
void landed(World& world, u32 slot, f32 fallSpeed);       // Breakfall
f32 perkSpeed(const World& world, u32 slot);              // speed multiplier from perks (boost, Shadow Step while crouched)

// Abilities.cpp
void updateAbilities(World& world); // ability button → the set's ability; firewalls, frost fields and vines over time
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

// Shared helpers
inline f32 flatDistance2(const Vec3& a, const Vec3& b) {
    const f32 dx = a.x - b.x, dz = a.z - b.z;
    return dx * dx + dz * dz;
}
inline Vec3 pawnAt(const WorldState& s, u32 slot) { // position of a slot's character (origin without one)
    const Pawn* p = playerPawn(s, slot);
    return p ? p->position : Vec3{};
}

} // namespace fusetag
