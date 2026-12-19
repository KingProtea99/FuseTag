// Cauldrons (rules v3, docs/RULES_V3.md 3): a survivor holds interact within cauldronRange of a free cauldron that isn't done and
// circles the mouse to stir (docs/IMPROVEMENTS_2026-12-09b.md 4.2). One stirrer at a time. The circling comes in as GameInput::stirTurn
// (degrees per tick) and is smoothed into PlayerSlot::stirRate; every tick it goes the right way (stirDir) between stirMinRate and
// stirMaxRate turns a second adds one tick to the cauldron's progress, which is shared: it stays when they stop and anyone may go on.
// brewTime of progress makes it done (CauldronDone); cauldronsNeeded done power the exit gates (sim/Exits.cpp).
// Reverse check (instead of DbD's skill check needle): every skillCheckMin..Max ticks of stirring (Pcg32) a check is announced
// (SkillCheck event); skillWarn ticks later the direction flips, and the stirrer has skillZone ticks (Steady Hands: longer) to circle
// the new way. Within skillGreat it is a great (SkillGreat and skillGreatBonus percent of brewTime); later a pass (SkillHit); not at all
// a fail: a CauldronFail event (heard map-wide), a loud noise (Quiet Brew: none) and no progress for skillFailPause.
// Interference: letting go, being pushed out of range or hit stops stirring (progress kept). A tagger holding Space at a cauldron with
// progress for kickTime (Quick Hands: shorter) kicks it: kickPenalty of brewTime is lost, the stirrer lets go, and the cauldron can't be
// used for kickLockout.
#include "sim/systems/Cauldrons.h"
#include "sim/Queries.h"
#include "sim/systems/Exits.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Info.h"
#include "sim/systems/Match.h"
#include "sim/systems/Perks.h"
#include "sim/tuning/CauldronTuning.h"

#include <algorithm>
#include <cmath>

namespace fusetag {
namespace {

bool inCauldronRange(const World& world, u32 slot, u32 cauldron) {
    const Pawn* pawn = playerPawn(world.state, slot);
    const f32 r = tuningOf<CauldronTuning>(world).cauldronRange;
    return pawn && cauldron < world.state.cauldronCount &&
           flatDistance2(pawn->position, world.state.cauldrons[cauldron].position) <= r * r &&
           sameFloor(world, *pawn, world.state.cauldrons[cauldron].position.y);
}

u32 nearestCauldron(const World& world, u32 slot) {
    const WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    if (!pawn) return kNoSlot;
    u32 best = kNoSlot;
    f32 bestD2 = tuningOf<CauldronTuning>(world).cauldronRange * tuningOf<CauldronTuning>(world).cauldronRange;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        if (!sameFloor(world, *pawn, s.cauldrons[i].position.y)) continue;
        const f32 d2 = flatDistance2(s.cauldrons[i].position, pawn->position);
        if (d2 <= bestD2 && (best == kNoSlot || d2 < bestD2)) best = i, bestD2 = d2;
    }
    return best;
}

bool canStir(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return isSurvivor(p) && p.health != Health::Downed;
}

bool canKick(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return isTagger(p) && !frozen(world.state, slot) && p.lunge == 0;
}

// A tagger may kick a cauldron with progress that isn't done or locked
bool kickable(const World& world, const CauldronSpot& c) { return c.progress > 0 && !c.done && c.lockout.ready(world.state.tick); }

u32 kickTicks(const World& world, u32 slot) {
    const PerkKind* quick = perkOf(world, slot, PerkEffect::QuickHands);
    const f32 base = static_cast<f32>(tuningOf<CauldronTuning>(world).kickTime.value);
    return static_cast<u32>(quick ? base * (1.0f - quick->amount) : base);
}

} // namespace

// Steady Hands: longer to turn the other way
u32 skillZoneTicks(const World& world, u32 slot) {
    const u32 base = tuningOf<CauldronTuning>(world).skillZone.value;
    const PerkKind* steady = perkOf(world, slot, PerkEffect::SteadyHands);
    return steady ? static_cast<u32>(static_cast<f32>(base) * steady->amount) : base;
}

namespace {

// Turns per second -> degrees per tick
f32 degPerTick(const World& world, f32 turnsPerSecond) {
    return turnsPerSecond * 360.0f / static_cast<f32>(std::max(world.tickRate, 1u)); // const-ok: degrees in a turn
}

u32 nextCheckDelay(World& world) {
    const CauldronTuning& tCauldron = tuningOf<CauldronTuning>(world);
    const u32 lo = tCauldron.skillCheckMin.value, hi = std::max(tCauldron.skillCheckMax.value, lo);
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
            if (p.actionTarget < s.cauldronCount)
                s.cauldrons[p.actionTarget].progress += tuningOf<CauldronTuning>(world).brewTime.value * tuningOf<CauldronTuning>(world).skillGreatBonus / 100; // const-ok: percent
            world.events.push(makeEvent(EventKind::SkillGreat, static_cast<u8>(slot), at, 0.0f));
        } else {
            world.events.push(makeEvent(EventKind::SkillHit, static_cast<u8>(slot), at, 0.0f));
        }
        return;
    }
    // Boil Over (a tagger's perk): a longer pause and the cauldron shown to taggers. Steady Hands: the pause shorter
    u32 pause = tuningOf<CauldronTuning>(world).skillFailPause.value;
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
    if (!hasPerk(world, slot, PerkEffect::QuietBrew)) loudNoise(world, slot, at);
    else perkUsed(world, slot, PerkEffect::QuietBrew);
    world.events.push(makeEvent(EventKind::CauldronFail, static_cast<u8>(slot), at, 0.0f));
}

void stir(World& world, u32 slot) {
    WorldState& s = world.state;
    const CauldronTuning& tCauldron = tuningOf<CauldronTuning>(world);
    PlayerSlot& p = s.slots[slot];
    ++p.actionTicks;
    const f32 turn = static_cast<f32>(stirInput(world, slot)) * kStirTurnUnit;
    p.stirRate += (turn - p.stirRate) * std::clamp(tCauldron.stirSmooth, 0.0f, 1.0f);
    CauldronSpot& c = s.cauldrons[p.actionTarget];
    if (p.stirPause.ready(s.tick) && !stirTooSlow(world, slot) && !stirTooFast(world, slot)) {
        const u32 step = hasteTick(world, slot) ? 2u : 1u;
        c.progress += step;
        p.brewed += step;
    }
    if (p.skillStart == 0 && p.skillNext.ready(s.tick)) { // announce a reverse check
        p.skillStart = s.tick + 1 + tCauldron.skillWarn.value;
        if (hasPerk(world, slot, PerkEffect::SteadyHands)) perkUsed(world, slot, PerkEffect::SteadyHands);
        world.events.push(makeEvent(EventKind::SkillCheck, static_cast<u8>(slot), c.position, 0.0f));
    } else if (p.skillStart != 0 && s.tick + 1 >= p.skillStart) { // before that it is the warning
        if (s.tick + 1 == p.skillStart) p.stirDir = -p.stirDir; // the arrow flips
        const u32 elapsed = s.tick + 1 - p.skillStart;
        if (p.stirRate * static_cast<f32>(p.stirDir) >= degPerTick(world, tCauldron.stirMinRate)) endSkillCheck(world, slot, true, elapsed <= tCauldron.skillGreat.value);
        else if (elapsed >= skillZoneTicks(world, slot)) endSkillCheck(world, slot, false, false);
    }
    if (c.progress < tCauldron.brewTime.value) return;
    c.progress = tCauldron.brewTime.value;
    c.done = true;
    ++s.cauldronsDone;
    cancelAction(world, slot); // StirStop, frees the cauldron
    world.events.push(makeEvent(EventKind::CauldronDone, static_cast<u8>(slot), c.position, static_cast<f32>(s.cauldronsDone)));
    if (!s.gatesPowered && s.cauldronsDone >= cauldronsNeeded(world)) powerGates(world);
}

void kick(World& world, u32 slot) {
    WorldState& s = world.state;
    const CauldronTuning& tCauldron = tuningOf<CauldronTuning>(world);
    PlayerSlot& p = s.slots[slot];
    CauldronSpot& c = s.cauldrons[p.actionTarget];
    if (++p.actionTicks < kickTicks(world, slot)) return;
    const u32 victim = c.user;
    const u32 penalty = static_cast<u32>(static_cast<f32>(tCauldron.brewTime.value) * tCauldron.kickPenalty);
    c.progress = c.progress > penalty ? c.progress - penalty : 0u;
    if (victim != kNoSlot) cancelAction(world, victim); // StirStop, frees the cauldron
    if (hasPerk(world, slot, PerkEffect::QuickHands)) perkUsed(world, slot, PerkEffect::QuickHands);
    c.lockout.start(s.tick, tCauldron.kickLockout);
    ++s.kicks;
    p.action = Action::None;
    p.actionTarget = kNoSlot;
    p.actionTicks = 0;
    world.events.push(makeEvent(EventKind::Kicked, static_cast<u8>(slot), c.position, 0.0f, victim != kNoSlot ? static_cast<u8>(victim) : kNoPlayer));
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
        // Survivors stir holding the primary button; a tagger kicks holding Space
        const bool held = (heldButtons(world, slot) & (isTagger(p) ? kButtonQuick : kButtonPrimary)) != 0;
        if (p.action == Action::Stir) {
            if (!held || !canStir(world, slot) || !inCauldronRange(world, slot, p.actionTarget)) cancelAction(world, slot);
            else stir(world, slot);
            continue;
        }
        if (p.action == Action::Kick) {
            const u32 c = p.actionTarget;
            if (!held || !canKick(world, slot) || !inCauldronRange(world, slot, c) || !kickable(world, s.cauldrons[c])) cancelAction(world, slot);
            else kick(world, slot);
            continue;
        }
        if (p.action != Action::None || !held || (!canStir(world, slot) && !canKick(world, slot))) continue;
        const u32 c = nearestCauldron(world, slot);
        if (c == kNoSlot) continue;
        CauldronSpot& cauldron = s.cauldrons[c];
        if (isSurvivor(p)) {
            if (cauldron.user != kNoSlot || cauldron.done || !cauldron.lockout.ready(s.tick)) continue;
            cauldron.user = slot;
            p.action = Action::Stir;
            p.actionTarget = c;
            p.actionTicks = 0;
            p.skillStart = 0;
            p.stirDir = 1; // always starts clockwise
            p.stirRate = 0.0f;
            p.skillNext.start(s.tick, nextCheckDelay(world));
            world.events.push(makeEvent(EventKind::StirStart, static_cast<u8>(slot), cauldron.position, 0.0f));
        } else if (kickable(world, cauldron)) {
            p.action = Action::Kick;
            p.actionTarget = c;
            p.actionTicks = 0;
            world.events.push(makeEvent(EventKind::KickStart, static_cast<u8>(slot), cauldron.position, 0.0f,
                                        cauldron.user != kNoSlot ? static_cast<u8>(cauldron.user) : kNoPlayer));
        }
    }
}

i32 stirInput(const World& world, u32 slot) {
    return botDriven(world, slot) ? world.state.slots[slot].botStir : world.inputs[slot].stirTurn;
}

bool stirTooFast(const World& world, u32 slot) {
    return std::fabs(world.state.slots[slot].stirRate) > degPerTick(world, tuningOf<CauldronTuning>(world).stirMaxRate);
}

bool stirTooSlow(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return p.stirRate * static_cast<f32>(p.stirDir) < degPerTick(world, tuningOf<CauldronTuning>(world).stirMinRate);
}

u32 cauldronsNeeded(const World& world) { return std::min(tuningOf<CauldronTuning>(world).cauldronsNeeded, world.state.cauldronCount); }

u32 cauldronQuery(const World& world, u32 slot, u32& mode) {
    const WorldState& s = world.state;
    mode = 0;
    if (!canStir(world, slot) && !canKick(world, slot)) return kNoSlot;
    const u32 c = nearestCauldron(world, slot);
    if (c == kNoSlot) return kNoSlot;
    const CauldronSpot& cauldron = s.cauldrons[c];
    if (cauldron.done) return kNoSlot;
    if (isTagger(s.slots[slot])) {
        if (!kickable(world, cauldron)) return kNoSlot;
        mode = 2; // const-ok: kick
    } else {
        if (cauldron.user != kNoSlot) return kNoSlot; // someone else stirs it
        mode = cauldron.lockout.ready(s.tick) ? 1u : 4u; // const-ok: query result codes (see Interact.cpp)
    }
    return c;
}

} // namespace fusetag
