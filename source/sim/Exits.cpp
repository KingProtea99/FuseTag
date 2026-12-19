// Exits (rules v3, docs/RULES_V3.md 4). Exit gates (ExitGate scene boxes) are walls until cauldronsNeeded cauldrons are done
// (powerGates). Then a survivor holding the primary button within gateReach of a closed gate opens it over gateOpenTime (one opener
// at a time, progress kept when they let go). An open gate has no body; a survivor whose centre is inside its box escapes. The first
// gate to open starts the collapse: more than collapseTime left is cut to collapseTime.
// The hatch: one EscapeHatch spot is picked at the start of a round (Pcg32); when hatchSurvivors or fewer survivors are left it opens,
// and a standing survivor within hatchRange pressing Space escapes at once.
#include "sim/systems/Escape.h"
#include "sim/Queries.h"
#include "sim/systems/Exits.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Info.h"
#include "sim/systems/Match.h"
#include "sim/systems/WorldBuild.h"
#include "sim/tuning/ExitTuning.h"
#include "sim/tuning/PawnTuning.h"

#include <algorithm>

namespace fusetag {
namespace {

f32 gateFloor(const GateSpot& g) { return g.center.y - g.halfExtents.y; }

// Flat distance from the pawn's centre to the gate box (0 inside)
f32 gateDistance2(const GateSpot& g, const Vec3& p) {
    const f32 dx = std::max(std::max(p.x - g.center.x, g.center.x - p.x) - g.halfExtents.x, 0.0f);
    const f32 dz = std::max(std::max(p.z - g.center.z, g.center.z - p.z) - g.halfExtents.z, 0.0f);
    return dx * dx + dz * dz;
}

bool inGateReach(const World& world, const Pawn& pawn, const GateSpot& g) {
    const f32 r = tuningOf<ExitTuning>(world).gateReach + tuningOf<PawnTuning>(world).pawnRadius;
    return gateDistance2(g, pawn.position) <= r * r && sameFloor(world, pawn, gateFloor(g));
}

bool canOpen(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return isSurvivor(p) && p.health != Health::Downed && !scripted(p) && playerPawn(world.state, slot) != nullptr;
}

void openGate(World& world, u32 gate) {
    WorldState& s = world.state;
    GateSpot& g = s.gates[gate];
    g.open = true;
    g.progress = tuningOf<ExitTuning>(world).gateOpenTime.value;
    if (g.body != mealkit::physics::kInvalidBody) world.physics.destroy(g.body);
    g.body = mealkit::physics::kInvalidBody;
    world.events.push(makeEvent(EventKind::GateOpened, kNoPlayer, g.center, static_cast<f32>(gate)));
    if (s.collapse) return;
    s.collapse = true;
    const u32 cut = s.tick + tuningOf<ExitTuning>(world).collapseTime.value;
    if (s.matchEnd > cut) s.matchEnd = cut;
    world.events.push(makeEvent(EventKind::CollapseStart, kNoPlayer, g.center,
                                static_cast<f32>((s.matchEnd - s.tick) / std::max(world.tickRate, 1u))));
}

} // namespace

void powerGates(World& world) {
    WorldState& s = world.state;
    if (s.gatesPowered) return;
    s.gatesPowered = true;
    world.events.push(makeEvent(EventKind::GatesPowered, kNoPlayer, {}, static_cast<f32>(s.cauldronsDone)));
}

void placeGates(World& world) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.gateCount; ++i) {
        GateSpot& g = s.gates[i];
        if (g.body != mealkit::physics::kInvalidBody) world.physics.destroy(g.body);
        g.body = staticBox(world, g.center, g.halfExtents);
        g.progress = 0;
        g.open = false;
        g.user = kNoSlot;
    }
    s.cauldronsDone = 0;
    s.gatesPowered = false;
    s.collapse = false;
    s.hatchOpen = false;
    s.hatch = s.hatchCount > 0 ? s.rng.below(s.hatchCount) : kNoSlot;
}

void updateExits(World& world) {
    WorldState& s = world.state;
    const ExitTuning& tExit = tuningOf<ExitTuning>(world);
    if (!matchPlaying(world)) return;
    // The hatch opens for the last survivors
    if (!s.hatchOpen && s.hatch != kNoSlot && tExit.hatchSurvivors > 0 && survivorsLeft(s) <= tExit.hatchSurvivors) {
        s.hatchOpen = true;
        world.events.push(makeEvent(EventKind::HatchOpened, kNoPlayer, s.hatchSpots[s.hatch], 0.0f));
    }
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const Pawn* pawn = playerPawn(s, slot);
        if (!isSurvivor(p) || !pawn || scripted(p)) continue;
        // Walking into an open gate escapes (downed survivors crawl out too)
        bool out = false;
        for (u32 i = 0; i < s.gateCount && !out; ++i) {
            const GateSpot& g = s.gates[i];
            out = g.open && gateDistance2(g, pawn->position) <= 0.0f && sameFloor(world, *pawn, gateFloor(g));
        }
        if (!out && s.hatchOpen && p.health != Health::Downed && (heldButtons(world, slot) & kButtonFast) != 0) {
            const Vec3& h = s.hatchSpots[s.hatch];
            out = flatDistance2(pawn->position, h) <= tExit.hatchRange * tExit.hatchRange && sameFloor(world, *pawn, h.y);
        }
        if (out) {
            escape(world, slot);
            continue;
        }
        // Opening a gate: hold the primary button
        const bool held = (heldButtons(world, slot) & kButtonPrimary) != 0;
        if (p.action == Action::Gate) {
            GateSpot& g = s.gates[p.actionTarget];
            if (!held || !canOpen(world, slot) || g.open || !inGateReach(world, *pawn, g)) {
                cancelAction(world, slot);
                continue;
            }
            ++p.actionTicks;
            g.progress += hasteTick(world, slot) ? 2u : 1u;
            if (g.progress >= tExit.gateOpenTime.value) {
                const u32 gate = p.actionTarget;
                g.user = kNoSlot;
                p.action = Action::None;
                p.actionTarget = kNoSlot;
                p.actionTicks = 0;
                openGate(world, gate);
            }
            continue;
        }
        if (p.action != Action::None || !held) continue;
        const u32 gate = gateQuery(world, slot);
        if (gate == kNoSlot) continue;
        s.gates[gate].user = slot;
        p.action = Action::Gate;
        p.actionTarget = gate;
        p.actionTicks = 0;
        world.events.push(makeEvent(EventKind::GateOpenStart, static_cast<u8>(slot), s.gates[gate].center, static_cast<f32>(gate)));
    }
}

void stopOpening(World& world, u32 slot) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.gateCount; ++i)
        if (s.gates[i].user == slot) s.gates[i].user = kNoSlot;
}

u32 gateQuery(const World& world, u32 slot) {
    const WorldState& s = world.state;
    if (!s.gatesPowered || !canOpen(world, slot)) return kNoSlot;
    const Pawn* pawn = playerPawn(s, slot);
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.gateCount; ++i) {
        const GateSpot& g = s.gates[i];
        if (g.open || g.user != kNoSlot || !inGateReach(world, *pawn, g)) continue;
        const f32 d2 = gateDistance2(g, pawn->position);
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

bool hatchQuery(const World& world, u32 slot) {
    const WorldState& s = world.state;
    if (!s.hatchOpen || !canOpen(world, slot)) return false;
    const Pawn* pawn = playerPawn(s, slot);
    const Vec3& h = s.hatchSpots[s.hatch];
    return flatDistance2(pawn->position, h) <= tuningOf<ExitTuning>(world).hatchRange * tuningOf<ExitTuning>(world).hatchRange && sameFloor(world, *pawn, h.y);
}

} // namespace fusetag
