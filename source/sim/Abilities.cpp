// Tagger abilities (one per character set, tables/sets.table; docs/DESIGN.md "Character sets"). The ability button uses it when it's
// ready (abilityReady: reset to the end of the hold on every swap), the tagger isn't held, stunned, swinging or holding interact.
//   Firewall:   a wall `abilitySize` wide `abilityRange` ahead, turned to where the tagger looks, blocking everyone for abilityTime;
//               anyone standing in it is pushed out to their side.
//   FrostField: survivors inside `abilitySize` m of where the tagger stood move abilityAmount slower for abilityTime.
//   Blink:      teleport abilityRange where the tagger looks, stopping before walls and bodies (a ray).
//   VineSnare:  a projectile flying abilityAmount m/s for abilityRange m; the first survivor within abilitySize is rooted for
//               abilityTime (can't move); a wall stops it.
#include "sim/Systems.h"

#include "mealkit/core/DetMath.h"

#include <cmath>

namespace fusetag {
namespace {

using mealkit::physics::BodyDesc;
using mealkit::physics::Motion;

Vec3 flatPerp(const Vec3& v) { return {-v.z, 0.0f, v.x}; }

bool isPawnBody(const World& world, mealkit::physics::BodyId body) {
    for (auto [id, pawn] : world.state.pawns)
        if (!pawn.ghost && pawn.mover.body == body) return true;
    return false;
}

void firewall(World& world, u32 slot, const CharacterSet& set) {
    WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    const Vec3 aim = s.slots[slot].aim;
    FireWall w;
    w.facing = aim;
    const f32 height = world.tuning.pawnHalfHeight * 2.0f; // const-ok: a body tall
    const f32 thickness = world.tuning.pawnRadius;
    w.halfExtents = {set.abilitySize * 0.5f, height * 0.5f, thickness * 0.5f};
    w.center = pawn->position + aim * set.abilityRange;
    w.center.y = pawn->position.y - pawn->mover.halfHeight + height * 0.5f;
    w.expires.start(s.tick, set.abilityTime);
    BodyDesc d;
    d.motion = Motion::Static;
    d.position = w.center;
    d.rotation = mealkit::detYawQuat(mealkit::detAtan2(aim.x, aim.z));
    w.body = world.physics.createBox(w.halfExtents, d);
    // Anyone standing in it goes out to their side (the tagger's side when right on it)
    const Vec3 across = flatPerp(aim);
    for (auto [id, other] : s.pawns) {
        if (other.ghost) continue;
        const Vec3 rel = other.position - w.center;
        const f32 along = rel.x * aim.x + rel.z * aim.z;
        const f32 side = rel.x * across.x + rel.z * across.z;
        const f32 r = world.tuning.pawnRadius;
        if (std::fabs(along) >= w.halfExtents.z + r || std::fabs(side) >= w.halfExtents.x + r) continue;
        const f32 dir = along > 0.0f ? 1.0f : -1.0f;
        Vec3 out = w.center + aim * (dir * (w.halfExtents.z + r + 0.05f)) + across * side; // const-ok: a hair past the face
        out.y = other.position.y;
        other.position = out;
        world.physics.setTransform(other.mover.body, out, mealkit::Quat{});
        mealkit::sim::setMoverVelocity(world.physics, other.mover, {});
    }
    s.firewalls.create(w);
}

void frostField(World& world, u32 slot, const CharacterSet& set) {
    FrostZone z;
    z.center = pawnAt(world.state, slot);
    z.radius = set.abilitySize;
    z.slow = set.abilityAmount;
    z.expires.start(world.state.tick, set.abilityTime);
    world.state.frostZones.create(z);
}

void blink(World& world, u32 slot, const CharacterSet& set) {
    WorldState& s = world.state;
    Pawn* pawn = s.pawns.get(s.slots[slot].pawn);
    const Vec3 aim = s.slots[slot].aim;
    const f32 r = world.tuning.pawnRadius;
    mealkit::physics::RayHit hit;
    f32 dist = set.abilityRange;
    if (world.physics.castRay(pawn->position, aim * set.abilityRange, hit, pawn->mover.body)) dist = hit.fraction * set.abilityRange;
    dist = std::max(dist - r - 0.1f, 0.0f); // const-ok: stop a hair before what it hit
    const Vec3 to = pawn->position + aim * dist;
    pawn->position = to;
    world.physics.setTransform(pawn->mover.body, to, mealkit::Quat{});
    mealkit::sim::setMoverVelocity(world.physics, pawn->mover, {});
    world.events.push(makeEvent(EventKind::Blink, static_cast<u8>(slot), to, dist));
}

void vineSnare(World& world, u32 slot, const CharacterSet& set) {
    const Vec3 aim = world.state.slots[slot].aim;
    Vine v;
    v.position = pawnAt(world.state, slot) + aim * (world.tuning.pawnRadius + set.abilitySize);
    v.direction = aim;
    v.speed = set.abilityAmount;
    v.left = set.abilityRange;
    v.radius = set.abilitySize;
    v.rootTicks = set.abilityTime.value;
    v.owner = slot;
    world.state.vines.create(v);
}

void useAbilities(World& world) {
    WorldState& s = world.state;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (!isTagger(p) || p.plain || !playerPawn(s, slot) || frozen(s, slot) || p.lunge != 0 || p.action != Action::None) continue;
        if ((heldButtons(world, slot) & kButtonSecondary) == 0 || !p.abilityReady.ready(s.tick)) continue;
        if (p.setId >= world.tables.sets.size()) continue;
        const CharacterSet& set = world.tables.sets[p.setId];
        p.abilityReady.start(s.tick, set.abilityCooldown);
        ++s.abilityUses[static_cast<u32>(set.ability)];
        world.events.push(makeEvent(EventKind::Ability, static_cast<u8>(slot), pawnAt(s, slot), static_cast<f32>(set.ability)));
        switch (set.ability) {
        case AbilityKind::Firewall: firewall(world, slot, set); break;
        case AbilityKind::FrostField: frostField(world, slot, set); break;
        case AbilityKind::Blink: blink(world, slot, set); break;
        case AbilityKind::VineSnare: vineSnare(world, slot, set); break;
        }
    }
}

void moveVines(World& world) {
    WorldState& s = world.state;
    for (auto [id, v] : s.vines) {
        const f32 step = std::min(v.speed * world.tickDt, v.left);
        mealkit::physics::RayHit hit;
        const bool wall = world.physics.castRay(v.position, v.direction * step, hit) && !isPawnBody(world, hit.body);
        v.position = v.position + v.direction * (wall ? step * hit.fraction : step);
        v.left -= step;
        // The first survivor in reach (slot order) is rooted
        u32 caught = kNoSlot;
        for (u32 slot = 0; slot < s.playerCount && caught == kNoSlot; ++slot) {
            const PlayerSlot& p = s.slots[slot];
            if (!isSurvivor(p) || p.health == Health::Downed || hidden(p) || scripted(p)) continue;
            const Pawn* pawn = playerPawn(s, slot);
            if (!pawn) continue;
            const f32 reach = v.radius + world.tuning.pawnRadius;
            const f32 dy = pawn->position.y - v.position.y;
            if (flatDistance2(pawn->position, v.position) <= reach * reach && std::fabs(dy) <= world.tuning.pawnHalfHeight + v.radius) caught = slot;
        }
        if (caught != kNoSlot) {
            s.slots[caught].rooted.start(s.tick, v.rootTicks);
            ++s.vineHits;
            world.events.push(makeEvent(EventKind::VineHit, static_cast<u8>(v.owner), v.position, 0.0f, static_cast<u8>(caught)));
        }
        if (caught != kNoSlot || wall || v.left <= 0.0f) s.vines.destroy(id);
    }
}

} // namespace

f32 frostSlow(const WorldState& state, u32 slot) {
    if (!isSurvivor(state.slots[slot])) return 1.0f;
    const Pawn* pawn = playerPawn(state, slot);
    if (!pawn) return 1.0f;
    f32 scale = 1.0f;
    for (auto [id, z] : state.frostZones)
        if (flatDistance2(pawn->position, z.center) <= z.radius * z.radius) scale *= 1.0f - z.slow;
    return scale;
}

void updateAbilities(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    useAbilities(world);
    for (auto [id, w] : s.firewalls)
        if (w.expires.ready(s.tick)) {
            world.events.push(makeEvent(EventKind::FirewallEnd, kNoPlayer, w.center, 0.0f));
            s.firewalls.destroy(id); // the body goes at the end of the tick (World::step)
        }
    for (auto [id, z] : s.frostZones)
        if (z.expires.ready(s.tick)) s.frostZones.destroy(id);
    moveVines(world);
}

} // namespace fusetag
