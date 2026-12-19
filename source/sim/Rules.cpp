// Rules as data (engine docs/MODULES.md "Composition"): RuleZone and RuleTimer scene objects are named by their `rule`, and
// tables/flow.table says what their events do. The action here, "game.speed", is a speed multiplier on a player;
// sim/Players.cpp reads it. assets/game.compose gives each kind its systems and sets the order.
#include "sim/World.h"
#include "sim/Queries.h"
#include "sim/systems/Rules.h"

#include "mealkit/core/SystemRegistry.h"
#include "mealkit/scene/SceneParts.h"

namespace fusetag {
namespace {

using mealkit::systems::Components;
using mealkit::systems::Context;

enum SpeedAction : u32 { kStart, kStop };

void stepSpeed(Context& c, Components<objects::Effects> all) {
    all.forEach([&](objects::Effects& fx, u32) { objects::expire(fx, c.tick); });
}

// The same source (the row's `from` tag) refreshes instead of stacking, and stops what it started
bool actSpeed(Context& c, objects::Effects& fx, u32, u32 action, f32 amount) {
    if (action == kStart) objects::start(fx, c.source, 0, amount, c.duration ? c.tick + c.duration : objects::kUntilStopped);
    else objects::stop(fx, c.source);
    return true;
}

} // namespace

MEALKIT_SYSTEM(gameSpeed, "game.speed") {
    system.component<objects::Effects>();
    system.actions = {"start", "stop"};
    system.onStep<objects::Effects, &stepSpeed>();
    system.onAct<objects::Effects, &actSpeed>();
}

// The scene's rule zones and timers become parts (mealkit/scene/SceneParts.h)
MEALKIT_SCENE_PART(ruleZone, RuleZone, "objects.trigger", objects::Trigger) {
    const mealkit::scene::Bounds b = mealkit::scene::areaBounds(entity);
    part.center = (b.min + b.max) * 0.5f;    // const-ok: midpoint
    part.halfSize = (b.max - b.min) * 0.5f; // const-ok: half
    return object.rule;
}

MEALKIT_SCENE_PART(ruleTimer, RuleTimer, "objects.timer", objects::Timer) {
    part.period = object.period;
    part.onTicks = object.onTime;
    part.startTick = object.start;
    return object.rule;
}

void runRules(World& world) {
    WorldState& s = world.state;

    // Players in the round with a character, by their feet (slot order): who zones see and what "All" rows reach
    u32 slots[mealkit::session::kMaxPlayers];
    Vec3 feet[mealkit::session::kMaxPlayers];
    u32 inRound = 0;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        if (!aliveInRound(s.slots[slot])) continue;
        const Pawn* pawn = playerPawn(s, slot);
        if (!pawn) continue;
        slots[inRound] = slot;
        feet[inRound] = {pawn->position.x, pawn->position.y - pawn->mover.halfHeight, pawn->position.z};
        ++inRound;
    }

    world.systems.clearEvents();
    world.systems.setVisitors("Player", slots, feet, inRound);
    world.systems.step(s.parts, s.tick);
}

void resetRules(World& world) {
    WorldState& s = world.state;
    for (u32 slot = 0; slot < s.playerCount; ++slot)
        if (objects::Effects* fx = s.parts.edit<objects::Effects>("Player", slot, "game.speed")) objects::clear(*fx);
    // everyone inside counts as entering again
    for (u32 zone = 0; zone < world.zoneCount; ++zone)
        if (objects::Trigger* t = s.parts.edit<objects::Trigger>("RuleZone", zone, "objects.trigger")) t->inside = 0;
}

f32 ruleSpeed(const WorldState& state, u32 slot) {
    const objects::Effects* fx = state.parts.find<objects::Effects>("Player", slot, "game.speed");
    return fx ? objects::product(*fx, 0, state.tick) : 1.0f;
}

} // namespace fusetag
