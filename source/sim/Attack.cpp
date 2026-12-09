// Tagger basic attack: pressing attack starts a swing; holding it lunges forward for up to lungeTime. Every swing tick checks for
// a survivor in reach and in front; the first one found is hit (state one step worse, knocked over as a ragdoll thrown away from the tagger
// for knockHitTime, then a short speed boost) and the tagger slows
// for hitCooldown. A swing that ends without a hit (released or out of lunge time) is a miss with missCooldown.
// Downed survivors, escaped players and the tagger's tag-back immunity target can't be hit.
#include "sim/Systems.h"

namespace fusetag {
namespace {

// The nearest survivor the tagger can hit this tick (slot order on ties), kNoSlot if none
u32 attackTarget(const World& world, u32 tagger) {
    const WorldState& s = world.state;
    const Tuning& t = world.tuning;
    const PlayerSlot& me = s.slots[tagger];
    const Pawn* hunter = playerPawn(s, tagger);
    if (!hunter) return kNoSlot;
    u32 best = kNoSlot;
    f32 bestD2 = t.attackRange * t.attackRange;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        const PlayerSlot& p = s.slots[slot];
        if (!isSurvivor(p) || p.health == Health::Downed || hidden(p)) continue;
        if (p.immuneFrom == tagger && !p.immune.ready(s.tick)) continue;
        const Pawn* runner = playerPawn(s, slot);
        if (!runner) continue;
        const f32 dy = runner->position.y - hunter->position.y;
        if (dy > t.attackHeight || -dy > t.attackHeight) continue;
        const f32 d2 = flatDistance2(runner->position, hunter->position);
        if (d2 >= bestD2) continue;
        const Vec3 to{runner->position.x - hunter->position.x, 0.0f, runner->position.z - hunter->position.z};
        const f32 along = to.x * me.aim.x + to.z * me.aim.z; // |to| * cos
        if (along < 0.0f || along * along < t.attackArc * t.attackArc * d2) continue;
        best = slot;
        bestD2 = d2;
    }
    return best;
}

void endSwing(World& world, u32 tagger, bool hit) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[tagger];
    p.lunge = 0;
    p.attackCooldown.start(s.tick, hit ? world.tuning.hitCooldown : world.tuning.missCooldown);
    if (!hit) world.events.push(makeEvent(EventKind::Miss, static_cast<u8>(tagger), pawnAt(s, tagger), 0.0f));
}

} // namespace

void hitSurvivor(World& world, u32 tagger, u32 survivor) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[survivor];
    if (!isSurvivor(p) || p.health == Health::Downed) return;
    if (!p.deadHard.ready(s.tick)) { // Dead Hard: the hit is withstood (the tagger's recovery still counts it as a hit)
        world.events.push(makeEvent(EventKind::DeadHardBlock, static_cast<u8>(survivor), pawnAt(s, survivor), 0.0f,
                                    tagger < s.playerCount ? static_cast<u8>(tagger) : kNoPlayer));
        return;
    }
    const Tuning& t = world.tuning;
    const Health next = p.health == Health::Healthy ? Health::Vulnerable : Health::Downed;
    p.hitBoost.start(s.tick, t.knockHitTime.value + t.hitBoostTime.value); // the burst comes once they are back up
    cancelAction(world, survivor); // a hit stops stirring, gathering and healing (progress kept)
    ++s.hits;
    if (tagger < s.playerCount) {
        ++s.slots[tagger].hits;
        s.slots[tagger].bloodlustTicks = 0; // a hit ends the tagger's bloodlust
    }
    // Thrown the way the blow went (from the tagger; without one, backward)
    Vec3 away = -p.aim;
    if (const Pawn* hunter = playerPawn(s, tagger)) {
        const Vec3 d{pawnAt(s, survivor).x - hunter->position.x, 0.0f, pawnAt(s, survivor).z - hunter->position.z};
        const f32 len = mealkit::length(d);
        if (len > 0.01f) away = d / len; // const-ok: not on top of each other
    }
    const Vec3 impulse = away * t.knockHitSpeed + Vec3{0.0f, t.knockHitUp, 0.0f};
    world.events.push(makeEvent(EventKind::Hit, static_cast<u8>(tagger), pawnAt(s, survivor), static_cast<f32>(next),
                                static_cast<u8>(survivor)));
    setHealth(world, survivor, next);
    if (next == Health::Vulnerable) knock(world, survivor, t.knockHitTime.value, impulse);
    else if (Pawn* body = s.pawns.get(p.pawn); body && body->limp) // downed: the ragdoll it just became flies off too
        mealkit::sim::knockRagdoll(world.physics, body->mover, 2u, impulse); // const-ok: limp now (kept limp while downed)
    if (next == Health::Downed) {
        ++s.downs;
        if (tagger < s.playerCount) ++s.slots[tagger].downs;
        world.events.push(makeEvent(EventKind::Downed, static_cast<u8>(survivor), pawnAt(s, survivor), 0.0f, static_cast<u8>(tagger)));
    }
}

void updateAttacks(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (!isTagger(p) || !playerPawn(s, slot)) {
            p.lunge = 0;
            continue;
        }
        const bool held = (heldButtons(world, slot) & kButtonPrimary) != 0;
        if (p.lunge == 0) {
            if (!held || frozen(s, slot) || !p.attackCooldown.ready(s.tick) || p.action != Action::None) continue;
            world.events.push(makeEvent(EventKind::Attack, static_cast<u8>(slot), pawnAt(s, slot), 0.0f));
        }
        ++p.lunge;
        const u32 target = attackTarget(world, slot);
        if (target != kNoSlot) {
            endSwing(world, slot, true);
            hitSurvivor(world, slot, target);
        } else if (!held || p.lunge >= t.lungeTime.value) {
            endSwing(world, slot, false);
        }
    }
}

} // namespace fusetag
