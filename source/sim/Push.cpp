// Pushing: a survivor taps the primary button while it has nothing to interact with (no cauldron or gate in reach) and
// shoves whoever stands in front: another survivor, an escaped survivor's statue or a decoration statue. Taggers are never pushed; neither are
// the downed and the hidden. The target nearest in front within pushRange and pushArc: a survivor is knocked over (a limp ragdoll thrown
// away for knockPushTime, sim/Players.cpp knock), a statue gets a horizontal speed (lighter bodies fly further, so a 30 kg statue slides
// more than a person) which the movement damps away; the pusher waits pushCooldown. Humans only: bots never push.
// Decoration statues (StatueSpot objects) are capsule movers like the escaped statues, so they weigh and slide the same.
#include "sim/Interact.h"
#include "sim/Queries.h"
#include "sim/systems/Match.h"
#include "sim/systems/Players.h"
#include "sim/systems/Push.h"
#include "sim/tuning/AttackTuning.h"
#include "sim/tuning/EngineTuning.h"
#include "sim/tuning/EscapeTuning.h"
#include "sim/tuning/KnockTuning.h"
#include "sim/tuning/PawnTuning.h"
#include "sim/tuning/PushTuning.h"

#include <cmath>

namespace fusetag {
namespace {

mealkit::sim::Mover makeStatueBody(World& world, const Vec3& position, u32 group) {
    mealkit::sim::MoverShape shape;
    shape.position = position;
    shape.halfHeight = tuningOf<PawnTuning>(world).pawnHalfHeight;
    shape.radius = tuningOf<PawnTuning>(world).pawnRadius;
    shape.mass = tuningOf<EscapeTuning>(world).statueMass;
    shape.group = group;
    return mealkit::sim::createMover(world.physics, mealkit::sim::MoveMode::Capsule, shape, tuningOf<mealkit::sim::MoveTuning>(world));
}

// Speed given to a body of this mass: pushSpeed for a person, more for lighter things
f32 pushSpeedFor(const World& world, f32 mass) {
    const f32 ratio = tuningOf<PawnTuning>(world).pawnMass / std::max(mass, 1.0f);
    return tuningOf<PushTuning>(world).pushSpeed * std::sqrt(ratio);
}

Vec3 flatUnitFrom(const Vec3& from, const Vec3& to) {
    const Vec3 d{to.x - from.x, 0.0f, to.z - from.z};
    const f32 len2 = d.x * d.x + d.z * d.z;
    return len2 < 1e-6f ? Vec3{} : d * (1.0f / std::sqrt(len2)); // const-ok: zero length
}

bool canPush(const World& world, u32 slot) {
    const WorldState& s = world.state;
    const PlayerSlot& p = s.slots[slot];
    return isSurvivor(p) && p.health != Health::Downed && !scripted(p) && p.action == Action::None && !frozen(s, slot) &&
           p.pushCooldown.ready(s.tick) && !botDriven(world, slot) && playerPawn(s, slot) != nullptr;
}

} // namespace

void addDecorStatue(World& world, const Vec3& feet, u32 look) {
    WorldState& s = world.state;
    if (s.decorCount >= kMaxDecor) {
        MEALKIT_WARN("More than %u statues - one skipped", kMaxDecor);
        return;
    }
    DecorStatue& d = s.decor[s.decorCount];
    d.look = look;
    d.position = feet + Vec3{0.0f, tuningOf<PawnTuning>(world).pawnHalfHeight, 0.0f};
    d.mover = makeStatueBody(world, d.position, mealkit::session::kMaxPlayers * 2 + 1 + s.decorCount); // const-ok: groups above every pawn id
    ++s.decorCount;
}

void updatePush(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool held = (heldButtons(world, slot) & kButtonPrimary) != 0;
        const bool pressed = held && !p.pushHeld;
        p.pushHeld = held;
        if (!pressed || !canPush(world, slot)) continue;
        if (findInteractions(world, slot).primary.kind != InteractKind::None) continue; // the button has work to do: no push
        const Pawn& me = *playerPawn(s, slot);
        const AttackTuning& tAttack = tuningOf<AttackTuning>(world);
        const EscapeTuning& tEscape = tuningOf<EscapeTuning>(world);
        const KnockTuning& tKnock = tuningOf<KnockTuning>(world);
        const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
        const PushTuning& tPush = tuningOf<PushTuning>(world);
        // The nearest body in front: survivors and escaped statues in slot order, then decoration statues in scene order
        u32 bestSlot = kNoSlot, bestDecor = kNoSlot;
        f32 bestD2 = tPush.pushRange * tPush.pushRange;
        auto consider = [&](const Vec3& at) {
            const Vec3 d = at - me.position;
            const f32 d2 = d.x * d.x + d.z * d.z;
            if (d2 > bestD2 || d2 < 1e-6f) return false; // const-ok: not on top of me
            const f32 inv = 1.0f / std::sqrt(d2);
            if ((d.x * p.aim.x + d.z * p.aim.z) * inv < tPush.pushArc) return false;
            if (std::fabs(d.y) > tAttack.attackHeight) return false; // another floor
            bestD2 = d2;
            return true;
        };
        for (u32 other = 0; other < s.playerCount; ++other) {
            const PlayerSlot& o = s.slots[other];
            if (other == slot || !o.connected || o.role == Role::Tagger || (o.role == Role::Survivor && o.health == Health::Downed)) continue;
            const Pawn* pawn = playerPawn(s, other);
            if (pawn && !pawn->ghost && consider(pawn->position)) bestSlot = other, bestDecor = kNoSlot;
        }
        for (u32 i = 0; i < s.decorCount; ++i)
            if (consider(s.decor[i].position)) bestDecor = i, bestSlot = kNoSlot;
        if (bestSlot == kNoSlot && bestDecor == kNoSlot) continue;
        p.pushCooldown.start(s.tick, tPush.pushCooldown);
        const Vec3 away = flatUnitFrom(me.position, bestSlot != kNoSlot ? playerPawn(s, bestSlot)->position : s.decor[bestDecor].position);
        if (bestSlot != kNoSlot && s.slots[bestSlot].role == Role::Survivor) { // a survivor is thrown over as a ragdoll for a moment
            const Vec3 at = playerPawn(s, bestSlot)->position;
            world.events.push(makeEvent(EventKind::Push, static_cast<u8>(slot), at, 0.0f, static_cast<u8>(bestSlot)));
            knock(world, bestSlot, tKnock.knockPushTime.value, away * pushSpeedFor(world, tPawn.pawnMass) + Vec3{0.0f, tKnock.knockPushUp, 0.0f});
        } else if (bestSlot != kNoSlot) { // an escaped survivor's statue slides
            Pawn* pawn = s.pawns.get(s.slots[bestSlot].pawn);
            const Vec3 v = mealkit::sim::moverVelocity(world.physics, pawn->mover);
            mealkit::sim::setMoverVelocity(world.physics, pawn->mover, Vec3{v.x, v.y, v.z} + away * pushSpeedFor(world, tEscape.statueMass));
            world.events.push(makeEvent(EventKind::Push, static_cast<u8>(slot), pawn->position, 0.0f, static_cast<u8>(bestSlot)));
        } else {
            DecorStatue& d = s.decor[bestDecor];
            const Vec3 v = mealkit::sim::moverVelocity(world.physics, d.mover);
            mealkit::sim::setMoverVelocity(world.physics, d.mover, v + away * pushSpeedFor(world, tEscape.statueMass));
            world.events.push(makeEvent(EventKind::Push, static_cast<u8>(slot), d.position, 0.0f, kNoPlayer));
        }
    }
}

void moveDecor(World& world) {
    WorldState& s = world.state;
    const mealkit::sim::MoveTuning& tMove = tuningOf<mealkit::sim::MoveTuning>(world);
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    for (u32 i = 0; i < s.decorCount; ++i) { // scene order; standing statues: no wish, so the movement's own damping slows a push
        DecorStatue& d = s.decor[i];
        mealkit::sim::move(world.physics, d.mover, {}, tMove, 1.0f, tPawn.gravity, world.tickDt);
    }
}

void senseDecor(World& world) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.decorCount; ++i) {
        DecorStatue& d = s.decor[i];
        mealkit::sim::senseMover(world.physics, d.mover, tuningOf<mealkit::sim::MoveTuning>(world), d.position, d.velocity);
    }
}

} // namespace fusetag
