// Bot brain on the nav grid (also drives players whose input has kButtonAuto: --bot and headless tests).
// Every botThink ticks a bot picks a task (with some jitter, which is also its reaction time), then follows a nav path to it:
//   tagger:   Grab the nearest downed survivor (hold interact) when it's at least as close as anyone standing, else Chase the
//             nearest survivor it may hit: straight at them when close, attack (held: lunge) when in reach and in front.
//             A survivor immune to it stirring nearer than that (within botKickRadius): Kick their cauldron
//   survivor: Flee a tagger inside botFleeRadius; else Heal an injured survivor within botHealRadius; else with all three herbs
//             Stir at the nearest free cauldron (hitting the timing check botReaction into the zone, missing botSkillMiss %), or Kick the nearest one in
//             use within botKickRadius when none is free; else Pickup a dropped herb
//             it needs, or Gather at the nearest source of a missing herb with stock; else Wander
//   downed:   Flee (crawl) from the nearest tagger. Escaped (statues): stand still (M5 makes them block taggers)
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

// Center of the nearest source in the map of a herb the slot still needs, with stock (kNoSlot if none)
u32 nearestSource(const World& world, u32 self, const Pawn& pawn) {
    const WorldState& s = world.state;
    const u8 missing = static_cast<u8>(neededHerbs(world, self) & ~s.slots[self].herbs);
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.herbSpotCount; ++i) {
        const HerbSpot& spot = s.herbSpots[i];
        if (spot.stock == 0 || (missing & (1u << spot.herb)) == 0) continue;
        const f32 d2 = flatDistance2(spot.position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

u32 nearestFreeCauldron(const World& world, u32 self, const Pawn& pawn) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        const CauldronSpot& c = s.cauldrons[i];
        if ((c.user != kNoSlot && c.user != self) || !c.lockout.ready(s.tick)) continue;
        const f32 d2 = flatDistance2(c.position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

// The nearest cauldron someone else stirs within botKickRadius (and that stirrer passes `who`), kNoSlot if none
template <class Who>
u32 nearestBusyCauldron(const World& world, u32 self, const Pawn& pawn, f32& bestD2, Who who) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    bestD2 = world.tuning.botKickRadius * world.tuning.botKickRadius;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        const CauldronSpot& c = s.cauldrons[i];
        if (c.user == kNoSlot || c.user == self || !who(s.slots[c.user])) continue;
        const f32 d2 = flatDistance2(c.position, pawn.position);
        if (d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

// A dropped herb the slot needs (pool slot, kNoSlot if none) and where it lies
u32 nearestDropped(const World& world, u32 self, const Pawn& pawn, Vec3& at) {
    const WorldState& s = world.state;
    const u8 missing = static_cast<u8>(neededHerbs(world, self) & ~s.slots[self].herbs);
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (auto [id, herb] : s.dropped) {
        if ((missing & (1u << herb.herb)) == 0) continue;
        const f32 d2 = flatDistance2(herb.position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = id.slot, bestD2 = d2, at = herb.position;
    }
    return best;
}

Vec3 groundAt(const Vec3& p, const Pawn& pawn) { return {p.x, pawn.position.y - pawn.mover.halfHeight, p.z}; }

void think(World& world, u32 self, const Pawn& pawn) {
    const Tuning& t = world.tuning;
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    p.botThink.start(s.tick, t.botThink.value + s.rng.below(t.botThink.value / 2 + 1));
    p.botTarget = kNoSlot;
    p.botTask = BotTask::Wander;
    if (p.role == Role::Escaped) {
        p.botGoal = feetOf(pawn);
    } else if (isTagger(p)) {
        f32 downD2 = 0.0f, upD2 = 0.0f;
        const u32 downed = nearest(world, self, pawn, downD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health == Health::Downed; });
        const u32 standing = nearest(world, self, pawn, upD2, [&](const PlayerSlot& o, u32) {
            return isSurvivor(o) && o.health != Health::Downed && !(o.immuneFrom == self && !o.immune.ready(s.tick));
        });
        // Grab the downed when it's at least as close as anyone standing (or nobody is)
        const bool grab = downed != kNoSlot && (standing == kNoSlot || downD2 <= upD2);
        p.botTarget = grab ? downed : standing;
        p.botTask = p.botTarget == kNoSlot ? BotTask::Wander : grab ? BotTask::Grab : BotTask::Chase;
        const Pawn* prey = p.botTarget == kNoSlot ? nullptr : playerPawn(s, p.botTarget);
        p.botGoal = prey ? feetOf(*prey) : wanderSpot(world, pawn);
        f32 kickD2 = 0.0f;
        const u32 kick = nearestBusyCauldron(world, self, pawn, kickD2, [&](const PlayerSlot& o) { return o.immuneFrom == self && !o.immune.ready(s.tick); });
        if (kick != kNoSlot && !grab && (standing == kNoSlot || kickD2 < upD2)) {
            p.botTask = BotTask::Kick;
            p.botTarget = kick;
            p.botGoal = groundAt(s.cauldrons[kick].position, pawn);
        }
    } else if (p.health == Health::Downed) {
        f32 d2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        p.botTask = BotTask::Flee;
        p.botGoal = hunter != kNoSlot ? fleeSpot(world, pawn, pawnAt(s, hunter)) : feetOf(pawn);
    } else {
        f32 d2 = 0.0f, hurtD2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        const u32 hurt = nearest(world, self, pawn, hurtD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health != Health::Healthy; });
        Vec3 dropAt;
        if (hunter != kNoSlot && d2 < t.botFleeRadius * t.botFleeRadius) {
            p.botTask = BotTask::Flee;
            p.botGoal = fleeSpot(world, pawn, pawnAt(s, hunter));
        } else if (hurt != kNoSlot && hurtD2 < t.botHealRadius * t.botHealRadius) {
            p.botTask = BotTask::Heal;
            p.botTarget = hurt;
            p.botGoal = feetOf(*playerPawn(s, hurt));
        } else if (hasAllHerbs(world, self) && (p.botTarget = nearestFreeCauldron(world, self, pawn)) != kNoSlot) {
            p.botTask = BotTask::Stir;
            p.botGoal = groundAt(s.cauldrons[p.botTarget].position, pawn);
        } else if (f32 kd2 = 0.0f; hasAllHerbs(world, self) &&
                   (p.botTarget = nearestBusyCauldron(world, self, pawn, kd2, [](const PlayerSlot&) { return true; })) != kNoSlot) {
            p.botTask = BotTask::Kick;
            p.botGoal = groundAt(s.cauldrons[p.botTarget].position, pawn);
        } else if ((p.botTarget = nearestDropped(world, self, pawn, dropAt)) != kNoSlot) {
            p.botTask = BotTask::Pickup;
            p.botGoal = groundAt(dropAt, pawn);
        } else if ((p.botTarget = nearestSource(world, self, pawn)) != kNoSlot) {
            p.botTask = BotTask::Gather;
            p.botGoal = groundAt(s.herbSpots[p.botTarget].position, pawn);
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
    if (p.role == Role::Escaped) return {};

    // Where the task is (a player, a source, a cauldron), and acting on it once in reach
    const Pawn* target = nullptr;
    Vec3 targetAt = p.botGoal;
    bool direct = false; // close enough to head straight at it
    switch (p.botTask) {
    case BotTask::Chase:
    case BotTask::Grab:
    case BotTask::Heal:
        target = p.botTarget != kNoSlot ? playerPawn(s, p.botTarget) : nullptr;
        if (target) targetAt = target->position;
        break;
    case BotTask::Gather:
        if (p.botTarget < s.herbSpotCount) targetAt = s.herbSpots[p.botTarget].position;
        break;
    case BotTask::Stir:
    case BotTask::Kick:
        if (p.botTarget < s.cauldronCount) targetAt = s.cauldrons[p.botTarget].position;
        break;
    default: break;
    }
    const Vec3 to{targetAt.x - pawn.position.x, 0.0f, targetAt.z - pawn.position.z};
    const f32 d2 = mealkit::lengthSq(to);
    if (p.botTask != BotTask::Wander && p.botTask != BotTask::Flee && d2 > 0.0001f) p.aim = to / std::sqrt(d2); // const-ok: zero length
    constexpr f32 kWell = 0.8f; // const-ok: act well inside a reach (squared distances below use it squared)
    switch (p.botTask) {
    case BotTask::Grab:
        if (target && d2 < t.swapRange * t.swapRange * kWell) {
            p.botButtons |= kButtonInteract;
            mealkit::sim::MoveIntent follow; // keeps up with a crawler; standing on top of the ghost body is fine
            if (d2 > t.pawnRadius * t.pawnRadius) follow.wish = p.aim;
            return follow;
        }
        break;
    case BotTask::Chase: {
        const f32 reach = t.attackRange * t.botAttackReach;
        if (target && d2 < reach * reach) p.botButtons |= kButtonAttack;
        break;
    }
    case BotTask::Heal:
        if (target && d2 < t.healRange * t.healRange * kWell) {
            p.botButtons |= kButtonInteract;
            return {};
        }
        break;
    case BotTask::Gather:
        if (d2 < t.gatherRange * t.gatherRange * kWell) {
            p.botButtons |= kButtonInteract;
            return {};
        }
        break;
    case BotTask::Kick:
        if (d2 < t.cauldronRange * t.cauldronRange * kWell) {
            p.botButtons |= kButtonInteract;
            return {};
        }
        break;
    case BotTask::Stir:
        if (d2 < t.cauldronRange * t.cauldronRange * kWell) {
            p.botButtons |= kButtonInteract;
            // Timing check: press botReaction after the needle enters the zone (in time while the zone is longer), except
            // botSkillMiss percent of the needles, pressed early (before the zone) instead
            if (p.skillStart != 0) {
                if (p.botSkillFor != p.skillStart) {
                    p.botSkillFor = p.skillStart;
                    p.botSkillMiss = s.rng.below(100) < t.botSkillMiss; // const-ok: percent
                }
                const u32 elapsed = s.tick + 1 - p.skillStart;
                const u32 pressAt = p.botSkillMiss ? p.skillZone / 2 : p.skillZone + std::min(t.botReaction.value, t.skillZone.value);
                if (elapsed >= pressAt) p.botButtons |= kButtonSkill;
            }
            return {};
        }
        break;
    default: break;
    }
    direct = (p.botTask == BotTask::Chase || p.botTask == BotTask::Grab || p.botTask == BotTask::Heal) && target &&
             d2 < t.botChaseDirect * t.botChaseDirect;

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
    if (direct) {
        goal = targetAt;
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
        if (p.botPathNext >= p.botPathCount && p.botTask != BotTask::Wander && p.botTask != BotTask::Flee) goal = targetAt; // last stretch
    }
    if (t.navDebug) {
        Vec3 from = feet;
        for (u32 k = p.botPathNext; k < p.botPathCount; ++k) {
            mealkit::debug::line(from, p.botPath[k], isTagger(p) ? mealkit::debug::kRed : mealkit::debug::kGreen);
            from = p.botPath[k];
        }
    }
    mealkit::sim::MoveIntent move;
    const Vec3 dir{goal.x - pawn.position.x, 0.0f, goal.z - pawn.position.z};
    const f32 len2 = mealkit::lengthSq(dir);
    if (len2 > 0.01f) move.wish = dir / std::sqrt(len2); // const-ok: stop distance squared
    if ((p.botTask == BotTask::Wander || p.botTask == BotTask::Flee) && mealkit::lengthSq(move.wish) > 0.0f) p.aim = move.wish;
    return move;
}

} // namespace fusetag
