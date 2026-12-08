// Cauldrons: a survivor holding all three of their herbs holds interact within cauldronRange of a free cauldron to stir. One user
// at a time. Progress is personal (PlayerSlot::stir): it stays when they stop and carries over to any cauldron; only a role swap
// resets it. stirTime of stirring escapes (Escape.cpp).
// Timing check: every skillCheckMin..Max ticks of stirring (Pcg32) the check is announced (SkillCheck event), skillWarn ticks later a
// needle sweeps for skillNeedle ticks with a success zone of skillZone ticks that starts skillZoneFrom..To percent into the sweep
// (Pcg32). Presses during the warning are ignored. Pressing skill inside the zone passes (the first skillGreat ticks of it are a
// great: SkillGreat and skillGreatBonus percent of stirTime of extra progress); pressing outside it or never pressing fails: a
// CauldronFail event (heard map-wide) and no progress for skillFailPause.
// Interference: letting go, being pushed out of range or hit stops stirring (progress kept). Anyone else (survivor or tagger)
// holding interact at a cauldron in use for kickTime kicks it: the stirrer stops and loses kickPenalty of stirTime, and the
// cauldron can't be used for kickLockout.
#include "sim/Systems.h"

namespace fusetag {
namespace {

bool inCauldronRange(const World& world, u32 slot, u32 cauldron) {
    const Pawn* pawn = playerPawn(world.state, slot);
    const f32 r = world.tuning.cauldronRange;
    return pawn && cauldron < world.state.cauldronCount &&
           flatDistance2(pawn->position, world.state.cauldrons[cauldron].position) <= r * r &&
           sameFloor(world, *pawn, world.state.cauldrons[cauldron].position.y);
}

u32 nearestCauldron(const World& world, u32 slot) {
    const WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    if (!pawn) return kNoSlot;
    u32 best = kNoSlot;
    f32 bestD2 = world.tuning.cauldronRange * world.tuning.cauldronRange;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        if (!sameFloor(world, *pawn, s.cauldrons[i].position.y)) continue;
        const f32 d2 = flatDistance2(s.cauldrons[i].position, pawn->position);
        if (d2 <= bestD2 && (best == kNoSlot || d2 < bestD2)) best = i, bestD2 = d2;
    }
    return best;
}

bool canStir(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return isSurvivor(p) && p.health != Health::Downed && !hidden(p) && hasAllHerbs(world, slot);
}

bool canKick(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return (isTagger(p) && !frozen(world.state, slot) && p.lunge == 0) || (isSurvivor(p) && p.health != Health::Downed && !hidden(p));
}

} // namespace

// Steady Hands: a wider success zone
u32 skillZoneTicks(const World& world, u32 slot) {
    const u32 base = world.tuning.skillZone.value;
    const PerkKind* steady = perkOf(world, slot, PerkEffect::SteadyHands);
    return steady ? static_cast<u32>(static_cast<f32>(base) * steady->amount) : base;
}

namespace {

u32 nextCheckDelay(World& world) {
    const Tuning& t = world.tuning;
    const u32 lo = t.skillCheckMin.value, hi = std::max(t.skillCheckMax.value, lo);
    return lo + world.state.rng.below(hi - lo + 1);
}

void endSkillCheck(World& world, u32 slot, bool success, bool great) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    p.skillStart = 0;
    p.skillNext.start(s.tick, nextCheckDelay(world));
    const Vec3 at = p.actionTarget < s.cauldronCount ? s.cauldrons[p.actionTarget].position : pawnAt(s, slot);
    if (success) {
        if (great) {
            p.stir += world.tuning.stirTime.value * world.tuning.skillGreatBonus / 100; // const-ok: percent
            world.events.push(makeEvent(EventKind::SkillGreat, static_cast<u8>(slot), at, 0.0f));
        } else {
            world.events.push(makeEvent(EventKind::SkillHit, static_cast<u8>(slot), at, 0.0f));
        }
        return;
    }
    // Boil Over (a tagger's perk): a longer pause and the cauldron shown to taggers. Steady Hands: the pause shorter
    u32 pause = world.tuning.skillFailPause.value;
    for (u32 tagger = 0; tagger < s.playerCount; ++tagger) {
        const PerkKind* boil = perkOf(world, tagger, PerkEffect::BoilOver);
        if (!boil) continue;
        pause = boil->time2.value;
        if (p.actionTarget < s.cauldronCount) s.cauldrons[p.actionTarget].revealed.start(s.tick, boil->time);
        perkUsed(world, tagger, PerkEffect::BoilOver);
        world.events.push(makeEvent(EventKind::CauldronRevealed, static_cast<u8>(tagger), at, 0.0f));
        break;
    }
    if (const PerkKind* steady = perkOf(world, slot, PerkEffect::SteadyHands)) pause = static_cast<u32>(static_cast<f32>(pause) * steady->amount2);
    p.stirPause.start(s.tick, pause);
    ++s.skillFails;
    if (p.actionTarget < s.cauldronCount) s.cauldrons[p.actionTarget].failedAt = s.tick + 1;
    world.events.push(makeEvent(EventKind::CauldronFail, static_cast<u8>(slot), at, 0.0f));
}

void stir(World& world, u32 slot) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    PlayerSlot& p = s.slots[slot];
    ++p.actionTicks;
    if (p.stirPause.ready(s.tick)) ++p.stir;
    // The timing check: a needle starts, then the first press (or the needle running out) decides it
    if (p.skillStart == 0 && p.skillNext.ready(s.tick)) {
        const u32 needle = std::max(t.skillNeedle.value, 1u), zone = std::min(skillZoneTicks(world, slot), needle);
        const u32 lo = std::min(needle * t.skillZoneFrom / 100, needle - zone); // const-ok: percent. Never right after the needle starts
        const u32 hi = std::min(needle * std::max(t.skillZoneTo, t.skillZoneFrom) / 100, needle - zone); // const-ok: percent
        p.skillStart = s.tick + 1 + t.skillWarn.value; // the needle starts after the warning
        if (hasPerk(world, slot, PerkEffect::SteadyHands)) perkUsed(world, slot, PerkEffect::SteadyHands);
        p.skillZone = lo + s.rng.below(hi > lo ? hi - lo + 1 : 1u);
        world.events.push(makeEvent(EventKind::SkillCheck, static_cast<u8>(slot), s.cauldrons[p.actionTarget].position,
                                    static_cast<f32>(p.skillZone) / static_cast<f32>(world.tickRate)));
    } else if (p.skillStart != 0 && s.tick + 1 >= p.skillStart) { // before that it is the warning: presses are ignored
        const u32 elapsed = s.tick + 1 - p.skillStart;
        if ((heldButtons(world, slot) & kButtonFast) != 0) {
            const bool hit = elapsed >= p.skillZone && elapsed <= p.skillZone + skillZoneTicks(world, slot);
            endSkillCheck(world, slot, hit, hit && elapsed <= p.skillZone + t.skillGreat.value);
        } else if (elapsed >= t.skillNeedle.value) {
            endSkillCheck(world, slot, false, false);
        }
    }
    if (p.stir >= t.stirTime.value) escape(world, slot);
}

void kick(World& world, u32 slot) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    PlayerSlot& p = s.slots[slot];
    CauldronSpot& c = s.cauldrons[p.actionTarget];
    if (++p.actionTicks < t.kickTime.value) return;
    const u32 victim = c.user;
    PlayerSlot& v = s.slots[victim];
    const u32 penalty = static_cast<u32>(static_cast<f32>(t.stirTime.value) * t.kickPenalty);
    v.stir = v.stir > penalty ? v.stir - penalty : 0u;
    cancelAction(world, victim); // StirStop, frees the cauldron
    c.lockout.start(s.tick, t.kickLockout);
    ++s.kicks;
    p.action = Action::None;
    p.actionTarget = kNoSlot;
    p.actionTicks = 0;
    world.events.push(makeEvent(EventKind::Kicked, static_cast<u8>(slot), c.position, 0.0f, static_cast<u8>(victim)));
}

} // namespace

void stopStirring(World& world, u32 slot) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.cauldronCount; ++i)
        if (s.cauldrons[i].user == slot) s.cauldrons[i].user = kNoSlot;
    s.slots[slot].skillStart = 0;
}

void updateCauldrons(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        // Survivors stir and kick holding the primary button; a tagger kicks holding Space
        const bool held = (heldButtons(world, slot) & (isTagger(p) ? kButtonQuick : kButtonPrimary)) != 0;
        if (p.action == Action::Stir) {
            if (!held || !canStir(world, slot) || !inCauldronRange(world, slot, p.actionTarget)) cancelAction(world, slot);
            else stir(world, slot);
            continue;
        }
        if (p.action == Action::Kick) {
            const u32 c = p.actionTarget;
            if (!held || !canKick(world, slot) || !inCauldronRange(world, slot, c) || s.cauldrons[c].user == kNoSlot || s.cauldrons[c].user == slot)
                cancelAction(world, slot);
            else kick(world, slot);
            continue;
        }
        if (p.action != Action::None || !held || !canKick(world, slot)) continue;
        const u32 c = nearestCauldron(world, slot);
        if (c == kNoSlot) continue;
        CauldronSpot& cauldron = s.cauldrons[c];
        if (cauldron.user == kNoSlot) {
            if (!canStir(world, slot) || !cauldron.lockout.ready(s.tick)) continue;
            cauldron.user = slot;
            p.action = Action::Stir;
            p.actionTarget = c;
            p.actionTicks = 0;
            p.skillStart = 0;
            p.skillNext.start(s.tick, nextCheckDelay(world));
            world.events.push(makeEvent(EventKind::StirStart, static_cast<u8>(slot), cauldron.position, 0.0f));
        } else if (cauldron.user != slot) {
            p.action = Action::Kick;
            p.actionTarget = c;
            p.actionTicks = 0;
            world.events.push(makeEvent(EventKind::KickStart, static_cast<u8>(slot), cauldron.position, 0.0f,
                                        static_cast<u8>(cauldron.user)));
        }
    }
}

u32 cauldronQuery(const World& world, u32 slot, u32& mode) {
    const WorldState& s = world.state;
    mode = 0;
    if (!canKick(world, slot)) return kNoSlot;
    const u32 c = nearestCauldron(world, slot);
    if (c == kNoSlot) return kNoSlot;
    const CauldronSpot& cauldron = s.cauldrons[c];
    if (cauldron.user == kNoSlot) {
        if (!isSurvivor(s.slots[slot])) return kNoSlot; // a tagger can't use a free cauldron
        mode = !canStir(world, slot) ? 3u : !cauldron.lockout.ready(s.tick) ? 4u : 1u; // const-ok: query result codes (see Interact.cpp)
    } else if (cauldron.user != slot) {
        mode = 2; // const-ok: kick
    } else {
        return kNoSlot;
    }
    return c;
}

} // namespace fusetag
