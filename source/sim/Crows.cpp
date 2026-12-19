// Crows (rules v3, docs/RULES_V3.md 5): a survivor who does nothing meaningful for crowStage1/2/3 draws crows, stage by stage; at the
// last stage taggers see where they are (the view shows it through walls, bots chase them). Meaningful: stirring, opening a gate,
// vaulting, raising or passing a barrier, being chased or downed, or moving more than crowMoveDistance from the anchor point (the
// anchor then moves there). Any of these clears the crows. Taggers and statues have none.
//
// A composition system ("game.crows", kind Player, assets/game.compose). The system sees only its own component, so updateCrows (the
// game's side, called where the crow rule sits among the others) writes what it needs to know into the component and steps it
// itself (Runner::stepByGame); the view and the bots read the stage with crowStage.
#include "sim/systems/Crows.h"
#include "sim/Queries.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Match.h"

#include "mealkit/core/SystemRegistry.h"

#include <cstring>

namespace fusetag {

// Settings in game.compose (`use game.crows`), seconds like .tuning
MEALKIT_STRUCT(CrowsTuning) {
    MEALKIT_FIELD(mealkit::Ticks, stage1, mealkit::Ticks::seconds(30.0f), "Stage 1: no meaningful action for (s)");
    MEALKIT_FIELD(mealkit::Ticks, stage2, mealkit::Ticks::seconds(45.0f), "Stage 2 (s)");
    MEALKIT_FIELD(mealkit::Ticks, stage3, mealkit::Ticks::seconds(60.0f), "Stage 3: taggers see the position (s)");
    MEALKIT_FIELD(mealkit::f32, moveDistance, 10.0f, "Moving this far from the anchor point is a meaningful action (m)");
};

// One per player slot
MEALKIT_STRUCT(CrowsState) {
    // Written by updateCrows before every step (what the system cannot see)
    MEALKIT_FIELD(bool, survivor, false, "A connected survivor");
    MEALKIT_FIELD(bool, hasPawn, false, "Has a character");
    MEALKIT_FIELD(bool, busy, false, "Doing something meaningful (a job, being chased or downed)");
    MEALKIT_FIELD(Vec3, position, {}, "Where the character is");
    // The system's own
    MEALKIT_FIELD(u32, idleTicks, 0, "Ticks without a meaningful action");
    MEALKIT_FIELD(u32, stage, 0, "Crow stage (0 = none, 3 = visible to taggers)");
    MEALKIT_FIELD(Vec3, anchor, {}, "The point movement is measured from");
};

namespace {

enum Event : u32 { kStage };

void setStage(mealkit::systems::Context& c, CrowsState& s, u32 slot, u32 stage) {
    if (s.stage == stage) return;
    s.stage = stage;
    c.emit(kStage, slot, mealkit::systems::kNoObject, static_cast<f32>(stage));
}

void step(mealkit::systems::Context& c, mealkit::systems::Components<CrowsState> all) {
    const CrowsTuning& t = c.tuningAs<CrowsTuning>();
    all.forEach([&](CrowsState& s, u32 slot) {
        if (!s.survivor || !s.hasPawn) {
            s.idleTicks = 0;
            if (s.hasPawn) s.anchor = s.position;
            setStage(c, s, slot, 0);
            return;
        }
        if (s.busy || flatDistance2(s.position, s.anchor) > t.moveDistance * t.moveDistance) {
            s.idleTicks = 0;
            s.anchor = s.position;
            setStage(c, s, slot, 0);
            return;
        }
        ++s.idleTicks;
        const u32 stage = s.idleTicks >= t.stage3.value ? 3u : s.idleTicks >= t.stage2.value ? 2u : s.idleTicks >= t.stage1.value ? 1u : 0u; // const-ok: stages
        setStage(c, s, slot, stage);
    });
}

} // namespace

MEALKIT_SYSTEM(gameCrows, "game.crows") {
    system.component<CrowsState>();
    system.tuningType<CrowsTuning>();
    system.events = {"stage"};
    system.kinds = {"Player"};
    system.onStep<CrowsState, &step>();
}

u32 crowStage(const WorldState& state, u32 slot) {
    const CrowsState* crows = state.parts.find<CrowsState>("Player", slot, "game.crows");
    return crows ? crows->stage : 0u;
}

void clearCrows(WorldState& state, u32 slot) {
    if (CrowsState* crows = state.parts.edit<CrowsState>("Player", slot, "game.crows")) {
        crows->idleTicks = 0;
        crows->stage = 0;
    }
}

void resetCrows(WorldState& state, u32 slot) {
    if (CrowsState* crows = state.parts.edit<CrowsState>("Player", slot, "game.crows")) *crows = CrowsState{};
}

void updateCrows(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        CrowsState* crows = s.parts.edit<CrowsState>("Player", slot, "game.crows");
        if (!crows) continue;
        const PlayerSlot& p = s.slots[slot];
        const Pawn* pawn = playerPawn(s, slot);
        crows->survivor = isSurvivor(p);
        crows->hasPawn = pawn != nullptr;
        if (pawn) crows->position = pawn->position;
        const bool working = p.action == Action::Stir || p.action == Action::Gate || p.action == Action::Vault ||
                             p.action == Action::Raise || p.action == Action::Pass;
        crows->busy = working || p.chasedBy != kNoSlot || p.health == Health::Downed;
    }
    const size_t before = world.systems.events().size();
    world.systems.stepSystem(s.parts, s.tick, "game.crows");
    const auto& events = world.systems.events();
    for (size_t i = before; i < events.size(); ++i) {
        const mealkit::systems::Runner::Fired& fired = events[i];
        if (std::strcmp(fired.system->name, "game.crows") != 0) continue;
        const u32 slot = fired.event.slot;
        world.events.push(makeEvent(EventKind::Crows, static_cast<u8>(slot), pawnAt(s, slot), fired.event.value));
    }
}

} // namespace fusetag
