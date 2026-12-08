// Perks that act on their own (docs/DESIGN.md "Perks"). The rest act where their rule lives: Quick Hands (Cabinets.cpp), Sealing Sill
// and Leap (Windows.cpp), Boil Over and Steady Hands (Cauldrons.cpp), Hunter's Eye and Lightweight (Info.cpp), Herb Sense (view only).
// Exhaustion perks (Dash, Breakfall, Leap, Shadow Step, Dead Hard) only trigger while not exhausted and then exhaust (Info.cpp).
//   Dash: starting to run → speed boost.         Breakfall: landing from amount2 m or higher → speed boost.
//   Shadow Step: crouched for `time` → `time2` of crouching at run speed without footprints.
//   Dead Hard: vulnerable and running, the skill press → attacks withstood for `time` (the tagger's swing still counts as a hit).
#include "sim/Systems.h"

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
    const PerkKind* fall = perkOf(world, slot, PerkEffect::Breakfall);
    if (!fall || !ready(world, slot) || world.state.slots[slot].health == Health::Downed) return;
    // Fall height from the landing speed: v² = 2 g h
    const f32 g = world.tuning.gravity.y < 0.0f ? -world.tuning.gravity.y : world.tuning.gravity.y;
    if (fallSpeed * fallSpeed < 2.0f * g * fall->amount2) return; // const-ok: v² = 2 g h
    boost(world, slot, *fall);
    exhaust(world, slot);
    perkUsed(world, slot, PerkEffect::Breakfall);
}

f32 perkSpeed(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return p.perkBoost.ready(world.state.tick) ? 1.0f : p.perkBoostMul;
}

void updatePerks(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (!isSurvivor(p) || p.health == Health::Downed || hidden(p)) {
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
        // Dead Hard: vulnerable, running, the skill press
        if (const PerkKind* dh = perkOf(world, slot, PerkEffect::DeadHard)) {
            if (p.health == Health::Vulnerable && p.running && ready(world, slot) && (heldButtons(world, slot) & kButtonSkill) != 0 &&
                p.action == Action::None) {
                p.deadHard.start(s.tick, dh->time);
                exhaust(world, slot);
                perkUsed(world, slot, PerkEffect::DeadHard);
            }
        }
    }
}

} // namespace fusetag
