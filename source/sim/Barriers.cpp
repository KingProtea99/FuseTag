// Magic barriers: an area across a passage. A survivor holds interact for barrierRaise near a lowered barrier to raise it: it
// becomes a static wall; taggers standing in it are pushed out to their side and stunned for barrierStun (no moving, attacking or
// interacting), survivors are only pushed out. Survivors cross a raised barrier by holding interact at it (a barrierPass scripted
// move, like a vault). Taggers can't cross: holding interact for barrierBreak breaks it, and a broken barrier is gone for good.
#include "sim/systems/Barriers.h"
#include "sim/Queries.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Info.h"
#include "sim/systems/Match.h"
#include "sim/systems/Players.h"
#include "sim/systems/WorldBuild.h"
#include "sim/tuning/BarrierTuning.h"
#include "sim/tuning/PawnTuning.h"

#include <cmath>

namespace fusetag {
namespace {

Vec3 flatPerp(const Vec3& axis) { return {-axis.z, 0.0f, axis.x}; }

f32 halfAlong(const BarrierSpot& b) { return b.axis.x != 0.0f ? b.halfExtents.x : b.halfExtents.z; }
f32 halfAcross(const BarrierSpot& b) { return b.axis.x != 0.0f ? b.halfExtents.z : b.halfExtents.x; }

// Within reach of a face of the barrier (or inside it) and within its width
bool nearBarrier(const World& world, const BarrierSpot& b, const Vec3& at) {
    const Vec3 d = at - b.center;
    const f32 along = std::fabs(d.x * b.axis.x + d.z * b.axis.z) - halfAlong(b);
    const Vec3 perp = flatPerp(b.axis);
    const f32 side = std::fabs(d.x * perp.x + d.z * perp.z);
    return along <= tuningOf<BarrierTuning>(world).barrierReach + tuningOf<PawnTuning>(world).pawnRadius && side <= halfAcross(b) + tuningOf<PawnTuning>(world).pawnRadius &&
           std::fabs(d.y) <= b.halfExtents.y + tuningOf<PawnTuning>(world).pawnHalfHeight;
}

u32 barrierTarget(const World& world, u32 slot, BarrierState state) {
    const WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.barrierCount; ++i) {
        const BarrierSpot& b = s.barriers[i];
        if (b.state != state || !nearBarrier(world, b, pawn->position)) continue;
        const f32 d2 = flatDistance2(b.center, pawn->position);
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

Vec3 pastFace(const World& world, const BarrierSpot& b, const Vec3& from, f32 side) {
    const Vec3 d = from - b.center;
    const Vec3 perp = flatPerp(b.axis);
    const f32 lateral = std::clamp(d.x * perp.x + d.z * perp.z, -halfAcross(b), halfAcross(b));
    Vec3 at = b.center + b.axis * (side * (halfAlong(b) + tuningOf<PawnTuning>(world).pawnRadius + tuningOf<BarrierTuning>(world).barrierReach * 0.25f)) + perp * lateral; // const-ok: a little past the face
    at.y = from.y;
    return at;
}

void raise(World& world, u32 index, u32 by) {
    WorldState& s = world.state;
    BarrierSpot& b = s.barriers[index];
    b.state = BarrierState::Raised;
    b.body = staticBox(world, b.center, b.halfExtents);
    world.events.push(makeEvent(EventKind::BarrierRaise, static_cast<u8>(by), b.center, 0.0f));
    if (by < s.playerCount && isSurvivor(s.slots[by])) perkBoost(world, by, PerkEffect::Trickster); // Trickster: a burst of speed
    // Anyone standing in the wall goes out to their side; taggers are stunned
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        Pawn* pawn = s.pawns.get(s.slots[slot].pawn);
        if (!pawn || pawn->ghost) continue;
        const Vec3 d = pawn->position - b.center;
        const f32 along = std::fabs(d.x * b.axis.x + d.z * b.axis.z);
        const Vec3 perp = flatPerp(b.axis);
        const f32 side = std::fabs(d.x * perp.x + d.z * perp.z);
        const f32 r = tuningOf<PawnTuning>(world).pawnRadius;
        if (along >= halfAlong(b) + r || side >= halfAcross(b) + r || std::fabs(d.y) > b.halfExtents.y + tuningOf<PawnTuning>(world).pawnHalfHeight) continue;
        const f32 dir = d.x * b.axis.x + d.z * b.axis.z >= 0.0f ? 1.0f : -1.0f;
        const Vec3 out = pastFace(world, b, pawn->position, dir);
        pawn->position = out;
        world.physics.setTransform(pawn->mover.body, out, mealkit::Quat{});
        mealkit::sim::setMoverVelocity(world.physics, pawn->mover, {});
        PlayerSlot& p = s.slots[slot];
        if (!isTagger(p)) continue;
        cancelAction(world, slot);
        p.lunge = 0;
        p.stunned.start(s.tick, tuningOf<BarrierTuning>(world).barrierStun);
        ++s.stuns;
        world.events.push(makeEvent(EventKind::BarrierStun, static_cast<u8>(slot), out, 0.0f, static_cast<u8>(by)));
    }
}

} // namespace

f32 barrierSide(const BarrierSpot& b, const Vec3& p) {
    const Vec3 d = p - b.center;
    return d.x * b.axis.x + d.z * b.axis.z >= 0.0f ? 1.0f : -1.0f;
}

void updateBarriers(World& world) {
    WorldState& s = world.state;
    const BarrierTuning& tBarrier = tuningOf<BarrierTuning>(world);
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (p.stunned.readyTick == s.tick && s.tick > 0)
            world.events.push(makeEvent(EventKind::StunEnd, static_cast<u8>(slot), pawnAt(s, slot), 0.0f));
        const bool held = (heldButtons(world, slot) & kButtonQuick) != 0;
        const bool survivor = isSurvivor(p) && p.health != Health::Downed && playerPawn(s, slot);
        const bool tagger = isTagger(p) && playerPawn(s, slot) && !frozen(s, slot) && p.lunge == 0;
        if (p.action == Action::Raise || p.action == Action::Break) {
            BarrierSpot& b = s.barriers[p.actionTarget];
            const bool raising = p.action == Action::Raise;
            const BarrierState need = raising ? BarrierState::Down : BarrierState::Raised;
            if (!held || !(raising ? survivor : tagger) || b.state != need || !nearBarrier(world, b, playerPawn(s, slot)->position)) {
                cancelAction(world, slot);
                continue;
            }
            if (++p.actionTicks < (raising ? tBarrier.barrierRaise.value : tBarrier.barrierBreak.value)) continue;
            const u32 index = p.actionTarget;
            b.user = kNoSlot;
            p.action = Action::None;
            p.actionTarget = kNoSlot;
            p.actionTicks = 0;
            if (raising) {
                raise(world, index, slot);
            } else {
                world.physics.destroy(b.body);
                b.body = mealkit::physics::kInvalidBody;
                b.state = BarrierState::Broken;
                world.events.push(makeEvent(EventKind::BarrierBreak, static_cast<u8>(slot), b.center, 0.0f));
            }
            continue;
        }
        if (p.action != Action::None || !held || !(survivor || tagger)) continue;
        if (survivor) {
            if (const u32 i = barrierTarget(world, slot, BarrierState::Raised); i != kNoSlot && s.barriers[i].sealed.ready(s.tick)) { // pass through
                const Vec3 from = playerPawn(s, slot)->position;
                p.moveFrom = from;
                p.moveTo = pastFace(world, s.barriers[i], from, -barrierSide(s.barriers[i], from));
                p.moveTicks = std::max(tBarrier.barrierPass.value, 1u);
                p.action = Action::Pass;
                p.actionTarget = i;
                p.actionTicks = 0;
                setGhost(world, slot, true);
                continue;
            }
            if (const u32 i = barrierTarget(world, slot, BarrierState::Down);
                i != kNoSlot && s.barriers[i].user == kNoSlot && s.barriers[i].sealed.ready(s.tick)) { // a sealed one can't be raised
                p.action = Action::Raise;
                p.actionTarget = i;
                p.actionTicks = 0;
                s.barriers[i].user = slot;
            }
        } else if (const u32 i = barrierTarget(world, slot, BarrierState::Raised); i != kNoSlot && s.barriers[i].user == kNoSlot) {
            p.action = Action::Break;
            p.actionTarget = i;
            p.actionTicks = 0;
            s.barriers[i].user = slot;
            world.events.push(makeEvent(EventKind::BarrierBreakStart, static_cast<u8>(slot), s.barriers[i].center, 0.0f));
        }
    }
}

u32 barrierQuery(const World& world, u32 slot, bool& pass) {
    const WorldState& s = world.state;
    const PlayerSlot& p = s.slots[slot];
    pass = false;
    const bool survivor = isSurvivor(p) && p.health != Health::Downed && playerPawn(s, slot);
    const bool tagger = isTagger(p) && playerPawn(s, slot) && !frozen(s, slot) && p.lunge == 0;
    if (survivor) {
        if (const u32 i = barrierTarget(world, slot, BarrierState::Raised); i != kNoSlot) {
            pass = true;
            return i;
        }
        const u32 i = barrierTarget(world, slot, BarrierState::Down);
        return i != kNoSlot && s.barriers[i].user == kNoSlot ? i : kNoSlot;
    }
    if (!tagger) return kNoSlot;
    const u32 i = barrierTarget(world, slot, BarrierState::Raised);
    return i != kNoSlot && s.barriers[i].user == kNoSlot ? i : kNoSlot;
}

} // namespace fusetag
