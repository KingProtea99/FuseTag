// Bot brain on the nav grid (also drives players whose input has kButtonAuto: --bot and headless tests).
// Every botThink ticks a bot decides where to go (with some jitter, which is also its reaction time), then follows a nav path there:
//   tagger:   the nearest downed survivor in reach to grab (hold interact), else the nearest survivor it may hit: straight at them
//             when close, attack (held: lunge) when in reach and in front
//   survivor: when a tagger is near, the sampled spot farthest from it; else an injured survivor nearby to heal (hold interact);
//             else a wander spot nearby
//   downed:   crawls away from the nearest tagger
// Bots see everyone (no hidden information yet). Paths are searched in slot order, at most botPathsPerTick per tick.
// The bot's buttons are state (PlayerSlot::botButtons), read by the systems through heldButtons().
#include "sim/Systems.h"

#include "mealkit/core/DetMath.h"
#include "mealkit/debug/DebugDraw.h"

#include <algorithm>
#include <cmath>

namespace fusetag {
namespace {

Vec3 feetOf(const Pawn& p) { return {p.position.x, p.position.y - p.mover.halfHeight, p.position.z}; }

Vec3 clampToArena(const World& world, Vec3 p) {
    return {std::clamp(p.x, world.arenaMin.x, world.arenaMax.x), p.y, std::clamp(p.z, world.arenaMin.z, world.arenaMax.z)};
}

// The nearest slot matching `want` (slot order on ties), with its squared distance
template <class Want>
u32 nearest(const World& world, u32 self, const Pawn& pawn, f32& bestD2, Want want) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        if (slot == self || !want(s.slots[slot], slot)) continue;
        const Pawn* other = playerPawn(s, slot);
        if (!other) continue;
        const f32 d2 = flatDistance2(other->position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = slot, bestD2 = d2;
    }
    return best;
}

u32 nearestTagger(const World& world, u32 self, const Pawn& pawn, f32& d2) {
    return nearest(world, self, pawn, d2, [](const PlayerSlot& p, u32) { return isTagger(p); });
}

// Of botFleeSamples random spots botFleeDistance away (on the nav grid, inside the arena), the one farthest from the hunter
Vec3 fleeSpot(World& world, const Pawn& pawn, const Vec3& hunter) {
    const Tuning& t = world.tuning;
    mealkit::Pcg32& rng = world.state.rng;
    const Vec3 feet = feetOf(pawn);
    Vec3 best = feet;
    f32 bestD2 = -1.0f;
    for (u32 i = 0; i < t.botFleeSamples; ++i) {
        const f32 angle = rng.range(-mealkit::kDetPi, mealkit::kDetPi);
        const Vec3 at = clampToArena(world, feet + Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * t.botFleeDistance);
        const u32 node = world.nav.empty() ? mealkit::sim::NavGrid::kNone : world.nav.nearest(at);
        const Vec3 spot = node == mealkit::sim::NavGrid::kNone ? at : world.nav.position(node);
        const f32 d2 = flatDistance2(spot, hunter);
        if (d2 > bestD2) bestD2 = d2, best = spot;
    }
    return best;
}

Vec3 wanderSpot(World& world, const Pawn& pawn) {
    mealkit::Pcg32& rng = world.state.rng;
    const f32 angle = rng.range(-mealkit::kDetPi, mealkit::kDetPi);
    const f32 dist = rng.range(0.5f, 1.0f) * world.tuning.botWanderRadius; // const-ok: at least half the radius
    return clampToArena(world, feetOf(pawn) + Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * dist);
}

void think(World& world, u32 self, const Pawn& pawn) {
    const Tuning& t = world.tuning;
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    p.botThink.start(s.tick, t.botThink.value + s.rng.below(t.botThink.value / 2 + 1));
    p.botTarget = kNoSlot;
    if (isTagger(p)) {
        f32 downD2 = 0.0f, upD2 = 0.0f;
        const u32 downed = nearest(world, self, pawn, downD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health == Health::Downed; });
        const u32 standing = nearest(world, self, pawn, upD2, [&](const PlayerSlot& o, u32) {
            return isSurvivor(o) && o.health != Health::Downed && !(o.immuneFrom == self && !o.immune.ready(s.tick));
        });
        // Grab the downed when it's at least as close as anyone standing (or nobody is)
        p.botTarget = downed != kNoSlot && (standing == kNoSlot || downD2 <= upD2) ? downed : standing;
        const Pawn* prey = p.botTarget == kNoSlot ? nullptr : playerPawn(s, p.botTarget);
        p.botGoal = prey ? feetOf(*prey) : wanderSpot(world, pawn);
    } else if (p.health == Health::Downed) {
        f32 d2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        p.botGoal = hunter != kNoSlot ? fleeSpot(world, pawn, pawnAt(s, hunter)) : feetOf(pawn);
    } else {
        f32 d2 = 0.0f, hurtD2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        const u32 hurt = nearest(world, self, pawn, hurtD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health != Health::Healthy; });
        if (hunter != kNoSlot && d2 < t.botFleeRadius * t.botFleeRadius) {
            p.botGoal = fleeSpot(world, pawn, pawnAt(s, hunter));
        } else if (hurt != kNoSlot && hurtD2 < t.botHealRadius * t.botHealRadius) {
            p.botTarget = hurt;
            p.botGoal = feetOf(*playerPawn(s, hurt));
        } else {
            p.botGoal = wanderSpot(world, pawn);
        }
    }
    p.botRepath = true;
}

} // namespace

mealkit::sim::MoveIntent botIntent(World& world, u32 self, const Pawn& pawn, u32& pathBudget) {
    const Tuning& t = world.tuning;
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    const Vec3 feet = feetOf(pawn);
    if (p.botThink.ready(s.tick)) think(world, self, pawn);
    p.botButtons = 0;

    // A target in reach: act on it instead of walking (taggers keep closing in while they swing)
    const Pawn* target = p.botTarget != kNoSlot ? playerPawn(s, p.botTarget) : nullptr;
    const PlayerSlot* other = target ? &s.slots[p.botTarget] : nullptr;
    if (target) {
        const Vec3 to{target->position.x - pawn.position.x, 0.0f, target->position.z - pawn.position.z};
        const f32 d2 = mealkit::lengthSq(to);
        if (d2 > 0.0001f) p.aim = to / std::sqrt(d2); // const-ok: zero length
        if (isTagger(p) && other->health == Health::Downed && d2 < t.swapRange * t.swapRange * 0.8f) { // const-ok: well inside reach
            p.botButtons |= kButtonInteract;
            mealkit::sim::MoveIntent follow; // keeps up with a crawler; standing on top of the ghost body is fine
            if (d2 > t.pawnRadius * t.pawnRadius) follow.wish = p.aim;
            return follow;
        }
        const f32 reach = t.attackRange * t.botAttackReach;
        if (isTagger(p) && other->health != Health::Downed && d2 < reach * reach) p.botButtons |= kButtonAttack;
        if (isSurvivor(p) && p.health != Health::Downed && other->health != Health::Healthy && d2 < t.healRange * t.healRange * 0.8f) { // const-ok: well inside reach
            p.botButtons |= kButtonInteract;
            return {};
        }
    }

    if (p.botRepath && pathBudget > 0) {
        --pathBudget;
        p.botRepath = false;
        u32 count = 0;
        if (!world.nav.empty())
            mealkit::sim::findPath(world.nav, world.navSearch, feet, p.botGoal, p.botPath.data(), kBotPathPoints, count, t.botPathExpand);
        if (count == 0) { // no grid or no path: head straight for the goal
            p.botPath[0] = p.botGoal;
            count = 1;
        }
        p.botPathCount = count;
        p.botPathNext = 0;
    }

    // Close to the target: straight at them. Else the next waypoint (reached within half a meter)
    Vec3 goal = feet;
    if (target && flatDistance2(target->position, pawn.position) < t.botChaseDirect * t.botChaseDirect) {
        goal = target->position;
    } else {
        constexpr f32 kReach2 = 0.25f; // const-ok: waypoint reach distance squared
        while (p.botPathNext < p.botPathCount) {
            const Vec3 w = p.botPath[p.botPathNext];
            if (flatDistance2(w, feet) > kReach2) {
                goal = w;
                break;
            }
            ++p.botPathNext;
        }
    }
    if (t.navDebug) {
        Vec3 from = feet;
        for (u32 k = p.botPathNext; k < p.botPathCount; ++k) {
            mealkit::debug::line(from, p.botPath[k], isTagger(p) ? mealkit::debug::kRed : mealkit::debug::kGreen);
            from = p.botPath[k];
        }
    }
    mealkit::sim::MoveIntent move;
    const Vec3 to{goal.x - pawn.position.x, 0.0f, goal.z - pawn.position.z};
    const f32 len2 = mealkit::lengthSq(to);
    if (len2 > 0.01f) move.wish = to / std::sqrt(len2); // const-ok: stop distance squared
    if (!target && mealkit::lengthSq(move.wish) > 0.0f) p.aim = move.wish; // look where it walks
    return move;
}

} // namespace fusetag
