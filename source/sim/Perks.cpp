// Perks that act on their own (docs/DESIGN.md "Perks"). The rest act where their rule lives: Quick Hands (Cauldrons.cpp), Sealing Sill
// and Leap (Windows.cpp), Boil Over and Steady Hands (Cauldrons.cpp), Hunter's Eye and Lightweight (Info.cpp), Brew Sense (view only).
// Exhaustion perks (Dash, Breakfall, Leap, Shadow Step, Dead Hard) only trigger while not exhausted and then exhaust (Info.cpp).
//   Dash: starting to run → speed boost.         Breakfall: landing from amount2 m or higher → speed boost, and the landing stiffness (Tuning::fallStun*) cut.
//   Shadow Step: crouched for `time` → `time2` of crouching at run speed without footprints.
//   Dead Hard: vulnerable and running, the skill press → attacks withstood for `time` (the tagger's swing still counts as a hit).
//              It doesn't exhaust (docs/IMPROVEMENTS_2026-12-09c/05_BALANCE.md 3): once per injury, recharged on becoming healthy.
// Second round (docs/IMPROVEMENTS_2026-12-09b.md 5.2): Premonition and Pursuer here; Hush, Dark Affinity (Info.cpp), Second Wind, Unbreakable
// (Health.cpp), Quiet Brew (Cauldrons.cpp), Trickster (Barriers.cpp), Last Breath (hasteTick: Health.cpp, Cauldrons.cpp, Exits.cpp), Soft Step
// (World.cpp terrorFraction); Predator's Ear and Ominous Aura are view only.
#include "sim/systems/Health.h"
#include "sim/Queries.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Info.h"
#include "sim/systems/Match.h"
#include "sim/systems/Perks.h"

#include "mealkit/core/DetMath.h"
#include "sim/tuning/BloodlustTuning.h"
#include "sim/tuning/PawnTuning.h"
#include "sim/tuning/PerkTuning.h"

#include <algorithm>
#include <cmath>

namespace fusetag {
namespace {

bool ready(const World& world, u32 slot) { return world.state.slots[slot].exhaust == 0; }

void boost(World& world, u32 slot, const PerkKind& k) {
    PlayerSlot& p = world.state.slots[slot];
    p.perkBoost.start(world.state.tick, k.time);
    p.perkBoostMul = k.amount;
}

} // namespace

void perkUsed(World& world, u32 slot, PerkEffect effect) {
    WorldState& s = world.state;
    ++s.perkUses[static_cast<u32>(effect)];
    world.events.push(makeEvent(EventKind::PerkUsed, static_cast<u8>(slot), pawnAt(s, slot), static_cast<f32>(effect)));
}

void startedRunning(World& world, u32 slot) {
    const PerkKind* dash = perkOf(world, slot, PerkEffect::Dash);
    if (!dash || !ready(world, slot)) return;
    boost(world, slot, *dash);
    exhaust(world, slot);
    perkUsed(world, slot, PerkEffect::Dash);
}

void landed(World& world, u32 slot, f32 fallSpeed) {
    PlayerSlot& p = world.state.slots[slot];
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    const PerkTuning& tPerk = tuningOf<PerkTuning>(world);
    // Fall height from the landing speed: v² = 2 g h
    const f32 g = tPawn.gravity.y < 0.0f ? -tPawn.gravity.y : tPawn.gravity.y;
    const f32 height = g > 0.0f ? fallSpeed * fallSpeed / (2.0f * g) : 0.0f; // const-ok: v² = 2 g h
    const PerkKind* fall = perkOf(world, slot, PerkEffect::Breakfall);
    const bool breakfall = fall && ready(world, slot);
    // Landing from a height stiffens for a moment, growing with the height (the downed and statues aren't); Breakfall cuts it,
    // taggers get fallStunTaggerMul of it
    if ((isSurvivor(p) || isTagger(p)) && p.health != Health::Downed && height >= tPerk.fallStunHeight) {
        const f32 span = tPerk.fallStunHeightLong - tPerk.fallStunHeight;
        const f32 k = span > 0.0f ? std::min((height - tPerk.fallStunHeight) / span, 1.0f) : 1.0f;
        const f32 shortest = static_cast<f32>(tPerk.fallStunTime.value);
        f32 ticks = shortest + (static_cast<f32>(tPerk.fallStunTimeLong.value) - shortest) * k;
        if (isTagger(p)) ticks *= tPerk.fallStunTaggerMul;
        if (breakfall && isSurvivor(p)) ticks *= 1.0f - tPerk.breakfallStunCut;
        const u32 stun = static_cast<u32>(ticks);
        if (stun > 0) {
            cancelAction(world, slot);
            p.stunned.start(world.state.tick, stun);
        }
    }
    if (!breakfall || p.health == Health::Downed) return;
    if (fallSpeed * fallSpeed < 2.0f * g * fall->amount2) return; // const-ok: v² = 2 g h
    boost(world, slot, *fall);
    exhaust(world, slot);
    perkUsed(world, slot, PerkEffect::Breakfall);
}

f32 perkSpeed(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    if (isTagger(p)) { // Pursuer: after chasing someone in sight for `time`
        const PerkKind* chase = perkOf(world, slot, PerkEffect::Pursuer);
        return chase && p.chaseTicks >= chase->time.value ? chase->amount : 1.0f;
    }
    return p.perkBoost.ready(world.state.tick) ? 1.0f : p.perkBoostMul;
}

void perkBoost(World& world, u32 slot, PerkEffect effect) {
    const PerkKind* k = perkOf(world, slot, effect);
    if (!k || (k->exhausts && !ready(world, slot))) return;
    boost(world, slot, *k);
    if (k->exhausts) exhaust(world, slot);
    perkUsed(world, slot, effect);
}

bool hasteTick(const World& world, u32 slot) {
    const PerkKind* last = perkOf(world, slot, PerkEffect::LastBreath);
    if (!last) return false;
    const WorldState& s = world.state;
    u32 left = 0;
    for (u32 i = 0; i < s.playerCount; ++i) left += s.slots[i].connected && isSurvivor(s.slots[i]) ? 1u : 0u;
    if (static_cast<f32>(left) > last->amount2) return false;
    const f32 extra = std::max(last->amount - 1.0f, 0.0f); // extra steps per tick: one whenever the running total passes a whole number
    return std::floor(static_cast<f32>(s.tick + 1) * extra) > std::floor(static_cast<f32>(s.tick) * extra);
}

// Chases (every tagger; docs/DBD: the chase is the base of Pursuer, bloodlust and the window block): a tagger with a survivor in sight within
// chaseRange is chasing; the nearest one seen is marked chased by them (PlayerSlot::chasedBy). Losing everyone resets the counts.
// Pursuer (a perk): after chasing for `time` the tagger runs faster. Bloodlust (base rule, DbD): chasing without a hit for bloodlustDelay
// and then every bloodlustInterval adds a tier (bloodlustTiers at most), each bloodlustStep faster; losing the chase or a hit ends it
static void updateChase(World& world, u32 slot) {
    WorldState& s = world.state;
    const BloodlustTuning& tBloodlust = tuningOf<BloodlustTuning>(world);
    const PerkTuning& tPerk = tuningOf<PerkTuning>(world);
    PlayerSlot& p = s.slots[slot];
    const Pawn* me = playerPawn(s, slot);
    u32 seen = kNoSlot;
    f32 seenD2 = tPerk.chaseRange * tPerk.chaseRange;
    if (me && !frozen(s, slot))
        for (u32 other = 0; other < s.playerCount; ++other) {
            const PlayerSlot& o = s.slots[other];
            const Pawn* pawn = playerPawn(s, other);
            if (!isSurvivor(o) || o.health == Health::Downed || !pawn) continue;
            const f32 d2 = flatDistance2(pawn->position, me->position);
            if (d2 > seenD2 || !lineOfSight(world, *me, pawn->position)) continue;
            seen = other;
            seenD2 = d2;
        }
    if (seen != kNoSlot && s.slots[seen].chasedBy == kNoSlot) s.slots[seen].chasedBy = slot;
    const u32 before = p.chaseTicks;
    p.chaseTicks = seen != kNoSlot ? p.chaseTicks + 1 : 0;
    if (const PerkKind* chase = perkOf(world, slot, PerkEffect::Pursuer); chase && before < chase->time.value && p.chaseTicks >= chase->time.value)
        perkUsed(world, slot, PerkEffect::Pursuer);
    p.bloodlustTicks = seen != kNoSlot ? p.bloodlustTicks + 1 : 0;
    u32 tier = 0;
    if (tBloodlust.bloodlustTiers > 0 && p.bloodlustTicks >= tBloodlust.bloodlustDelay.value)
        tier = std::min(1u + (p.bloodlustTicks - tBloodlust.bloodlustDelay.value) / std::max(tBloodlust.bloodlustInterval.value, 1u), tBloodlust.bloodlustTiers);
    if (tier != p.bloodlust) {
        p.bloodlust = tier;
        world.events.push(makeEvent(EventKind::Bloodlust, static_cast<u8>(slot), me ? me->position : Vec3{}, static_cast<f32>(tier)));
    }
}

// Premonition: a tagger within `amount` m looking at me (within amount2 degrees) with nothing between us; then `time` of rest
static void updatePremonition(World& world, u32 slot) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    const PerkKind* pre = perkOf(world, slot, PerkEffect::Premonition);
    const Pawn* me = playerPawn(s, slot);
    if (!pre || !me || !p.premonition.ready(s.tick)) return;
    const f32 cone = mealkit::detCos(pre->amount2 * (mealkit::kDetPi / 180.0f)); // const-ok: degrees to radians
    for (u32 other = 0; other < s.playerCount; ++other) {
        const PlayerSlot& o = s.slots[other];
        const Pawn* t = playerPawn(s, other);
        if (!isTagger(o) || !t) continue;
        const Vec3 d = me->position - t->position;
        const f32 flat2 = d.x * d.x + d.z * d.z;
        if (flat2 > pre->amount * pre->amount || flat2 < 0.01f) continue; // const-ok: on top of each other
        if ((d.x * o.aim.x + d.z * o.aim.z) < cone * std::sqrt(flat2) || !lineOfSight(world, *t, me->position)) continue;
        p.premonition.start(s.tick, pre->time);
        perkUsed(world, slot, PerkEffect::Premonition); // the view flashes the screen edge
        return;
    }
}

void updatePerks(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        s.slots[slot].chasedBy = kNoSlot; // marked again below by the taggers who see them this tick
    }
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (isTagger(p)) updateChase(world, slot);
        else p.chaseTicks = p.bloodlustTicks = p.bloodlust = 0;
    }
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (isSurvivor(p) && p.health != Health::Downed) updatePremonition(world, slot);
        if (!isSurvivor(p) || p.health == Health::Downed) {
            p.crouchTicks = 0;
            continue;
        }
        // Shadow Step: crouched long enough
        if (const PerkKind* step = perkOf(world, slot, PerkEffect::ShadowStep)) {
            if (p.crouching && p.shadow.ready(s.tick)) ++p.crouchTicks;
            else if (!p.crouching) p.crouchTicks = 0;
            if (p.crouchTicks >= step->time.value && ready(world, slot)) {
                p.crouchTicks = 0;
                p.shadow.start(s.tick, step->time2);
                exhaust(world, slot);
                perkUsed(world, slot, PerkEffect::ShadowStep);
            }
        }
        // Dead Hard: vulnerable, running, the skill press; once per injury, no exhaustion
        if (p.health == Health::Healthy) p.deadHardUsed = false;
        if (const PerkKind* dh = perkOf(world, slot, PerkEffect::DeadHard)) {
            const bool allowed = dh->exhausts ? ready(world, slot) : !p.deadHardUsed;
            if (p.health == Health::Vulnerable && p.running && allowed && (heldButtons(world, slot) & kButtonPerk) != 0 &&
                p.action == Action::None) {
                p.deadHard.start(s.tick, dh->time);
                if (dh->exhausts) exhaust(world, slot);
                else p.deadHardUsed = true;
                perkUsed(world, slot, PerkEffect::DeadHard);
                if (dh->amount > 1.0f) { // a burst of speed with the dodge (amount ×, for time2)
                    p.perkBoost.start(s.tick, dh->time2);
                    p.perkBoostMul = dh->amount;
                }
                world.events.push(makeEvent(EventKind::DeadHardStart, static_cast<u8>(slot), pawnAt(s, slot), 0.0f));
            }
        }
    }
}

} // namespace fusetag
