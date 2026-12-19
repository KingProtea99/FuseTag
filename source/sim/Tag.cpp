// Role swap: a tagger holds interact for swapHoldTime within swapRange of a downed survivor. Letting go, the survivor getting up
// or out of range (crawling away, or the tagger pushed off by bodies) cancels it. On success, on one tick:
//   the grabbed survivor → tagger (their set's tagger form), held for tagHold, ability cooldown reset to end with the hold;
//   the tagger → a healthy survivor with an escape boost, immune to that new tagger for tagBackImmunity.
// Cauldron progress belongs to the cauldrons (rules v3), so nothing is lost on a swap.
#include "sim/systems/Crows.h"
#include "sim/Queries.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Match.h"
#include "sim/systems/Players.h"
#include "sim/systems/Tag.h"
#include "sim/tuning/SwapTuning.h"

namespace fusetag {
namespace {

bool inGrabRange(const World& world, u32 tagger, u32 target) {
    const WorldState& s = world.state;
    if (target >= s.playerCount) return false;
    const PlayerSlot& p = s.slots[target];
    const Pawn* a = playerPawn(s, tagger);
    const Pawn* b = playerPawn(s, target);
    const f32 r = tuningOf<SwapTuning>(world).swapRange;
    return isSurvivor(p) && p.health == Health::Downed && a && b && flatDistance2(a->position, b->position) <= r * r && sameFloor(world, *a, *b);
}

// The nearest downed survivor in reach (slot order on ties)
u32 grabTarget(const World& world, u32 tagger) {
    const WorldState& s = world.state;
    const Pawn* me = playerPawn(s, tagger);
    if (!me) return kNoSlot;
    u32 best = kNoSlot;
    f32 bestD2 = tuningOf<SwapTuning>(world).swapRange * tuningOf<SwapTuning>(world).swapRange;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        const PlayerSlot& p = s.slots[slot];
        if (!isSurvivor(p) || p.health != Health::Downed) continue;
        const Pawn* other = playerPawn(s, slot);
        if (!other || !sameFloor(world, *me, *other)) continue;
        const f32 d2 = flatDistance2(other->position, me->position);
        if (d2 > bestD2 || (best != kNoSlot && d2 == bestD2)) continue; // in reach, the first slot on ties
        best = slot, bestD2 = d2;
    }
    return best;
}

} // namespace

void swapRoles(World& world, u32 tagger, u32 survivor) {
    WorldState& s = world.state;
    const SwapTuning& tSwap = tuningOf<SwapTuning>(world);
    PlayerSlot& from = s.slots[tagger];
    PlayerSlot& to = s.slots[survivor];
    cancelAction(world, tagger);
    cancelAction(world, survivor);
    const Vec3 at = (pawnAt(s, tagger) + pawnAt(s, survivor)) * 0.5f;
    // Both start fresh (the cauldrons keep their progress: it is shared)
    clearCrows(s, tagger);
    clearCrows(s, survivor);
    for (PlayerSlot* p : {&from, &to}) {
        p->stirPause = {};
        p->skillStart = 0;
        p->perkBoost = {};
        p->shadow = {};
        p->deadHard = {};
        p->rooted = {};
        p->crouchTicks = 0;
        p->leapPending = false;
    }
    // The grabbed survivor stands up as the new tagger
    to.role = Role::Tagger;
    to.health = Health::Healthy;
    to.recover = 0;
    to.knocked = {};
    refreshBody(world, survivor);
    to.hold.start(s.tick, tSwap.tagHold);
    to.abilityReady.start(s.tick, tSwap.tagHold);
    to.attackCooldown = {};
    to.lunge = 0;
    to.immune = {};
    to.immuneFrom = kNoSlot;
    to.hitBoost = {};
    to.boost = {};
    // The tagger becomes a healthy survivor who gets away
    from.role = Role::Survivor;
    from.health = Health::Healthy;
    from.recover = 0;
    from.lunge = 0;
    from.attackCooldown = {};
    from.hold = {};
    from.boost.start(s.tick, tSwap.escapeBoostTime);
    from.immune.start(s.tick, tSwap.tagBackImmunity);
    from.immuneFrom = survivor;
    ++from.swaps;
    ++s.swaps;
    world.events.push(makeEvent(EventKind::Swap, static_cast<u8>(tagger), at, 0.0f, static_cast<u8>(survivor)));
}

void updateGrabs(World& world) {
    WorldState& s = world.state;
    const SwapTuning& tSwap = tuningOf<SwapTuning>(world);
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool able = isTagger(p) && playerPawn(s, slot) && !frozen(s, slot) && p.lunge == 0;
        const bool held = (heldButtons(world, slot) & kButtonQuick) != 0;
        if (p.action == Action::Grab) {
            if (!able || !held || !inGrabRange(world, slot, p.actionTarget)) {
                cancelAction(world, slot);
                continue;
            }
            if (++p.actionTicks >= tSwap.swapHoldTime.value) swapRoles(world, slot, p.actionTarget);
            continue;
        }
        if (p.action != Action::None || !able || !held) continue;
        const u32 target = grabTarget(world, slot);
        if (target == kNoSlot) continue;
        p.action = Action::Grab;
        p.actionTarget = target;
        p.actionTicks = 0;
        world.events.push(makeEvent(EventKind::GrabStart, static_cast<u8>(slot), pawnAt(s, target), 0.0f, static_cast<u8>(target)));
    }
}

u32 grabQuery(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const bool able = isTagger(p) && playerPawn(world.state, slot) && !frozen(world.state, slot) && p.lunge == 0;
    return able ? grabTarget(world, slot) : kNoSlot;
}

} // namespace fusetag
