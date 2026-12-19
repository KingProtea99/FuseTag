// Tagger abilities (one per character set, tables/sets.table; docs/DESIGN.md "Character sets"). The ability button uses it when it's
// ready (abilityReady: reset to the end of the hold on every swap), the tagger isn't held, stunned, swinging or holding interact.
//   Firewall:   a wall `abilitySize` wide `abilityRange` ahead, turned to where the tagger looks, blocking everyone for abilityTime;
//               anyone standing in it is pushed out to their side.
//   FrostField: survivors inside `abilitySize` m of where the tagger stood move abilityAmount slower for abilityTime.
//   Blink:      teleport abilityRange where the tagger looks, stopping before walls and bodies (a ray).
//   VineSnare:  a projectile flying abilityAmount m/s for abilityRange m; the first survivor within abilitySize is rooted for
//               abilityTime (can't move); a wall stops it.
// Second round (docs/IMPROVEMENTS_2026-12-09b.md 5.1):
//   Gust:       survivors in sight within abilityRange ahead, inside abilityAmount degrees of the aim, are pushed abilitySize m away
//               (stopping before walls) and lose what they were doing.
//   Decoy:      a fake tagger runs straight ahead at abilityAmount m/s for abilityTime; it has the tagger's heartbeat.
//   Toll:       survivors within abilityRange leave footprints for abilityTime even walking or crouching.
//   SealNote:   the nearest window or barrier within abilityRange in front is sealed for abilityTime (survivors can't vault, raise or pass it).
#include "sim/systems/Abilities.h"
#include "sim/Queries.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Match.h"

#include "mealkit/core/DetMath.h"
#include "sim/tuning/PawnTuning.h"

#include <cmath>

namespace fusetag {
namespace {

using mealkit::physics::BodyDesc;
using mealkit::physics::Motion;

Vec3 flatPerp(const Vec3& v) { return {-v.z, 0.0f, v.x}; }

bool isPawnBody(const World& world, mealkit::physics::BodyId body) {
    for (auto [id, pawn] : world.state.pawns)
        if (pawnOwnsBody(pawn, body)) return true;
    return false;
}

void firewall(World& world, u32 slot, const CharacterSet& set) {
    WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    const Vec3 aim = s.slots[slot].aim;
    FireWall w;
    w.facing = aim;
    const f32 height = tuningOf<PawnTuning>(world).pawnHalfHeight * 2.0f; // const-ok: a body tall
    const f32 thickness = tuningOf<PawnTuning>(world).pawnRadius;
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
        if (other.ghost || other.limp) continue; // a ragdoll in the wall is shoved out by the physics
        const Vec3 rel = other.position - w.center;
        const f32 along = rel.x * aim.x + rel.z * aim.z;
        const f32 side = rel.x * across.x + rel.z * across.z;
        const f32 r = tuningOf<PawnTuning>(world).pawnRadius;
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
    const f32 r = tuningOf<PawnTuning>(world).pawnRadius;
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
    v.position = pawnAt(world.state, slot) + aim * (tuningOf<PawnTuning>(world).pawnRadius + set.abilitySize);
    v.direction = aim;
    v.speed = set.abilityAmount;
    v.left = set.abilityRange;
    v.radius = set.abilitySize;
    v.rootTicks = set.abilityTime.value;
    v.owner = slot;
    world.state.vines.create(v);
}

void gust(World& world, u32 slot, const CharacterSet& set) {
    WorldState& s = world.state;
    const Pawn* me = playerPawn(s, slot);
    const Vec3 aim = s.slots[slot].aim;
    const f32 cone = mealkit::detCos(set.abilityAmount * (mealkit::kDetPi / 180.0f)); // const-ok: degrees to radians
    for (u32 other = 0; other < s.playerCount; ++other) {
        PlayerSlot& o = s.slots[other];
        if (!isSurvivor(o) || o.health == Health::Downed || scripted(o)) continue;
        Pawn* pawn = s.pawns.get(o.pawn);
        if (!pawn || pawn->ghost || pawn->limp) continue;
        const Vec3 rel = pawn->position - me->position;
        const f32 flat = std::sqrt(rel.x * rel.x + rel.z * rel.z);
        if (flat < 0.01f || flat > set.abilityRange || std::fabs(rel.y) > tuningOf<PawnTuning>(world).pawnHalfHeight * 2.0f) continue; // const-ok: on top
        const Vec3 dir{rel.x / flat, 0.0f, rel.z / flat};
        if (dir.x * aim.x + dir.z * aim.z < cone || !lineOfSight(world, *me, pawn->position)) continue;
        mealkit::physics::RayHit hit;
        f32 dist = set.abilitySize;
        if (world.physics.castRay(pawn->position, dir * set.abilitySize, hit, pawn->mover.body)) dist = hit.fraction * set.abilitySize;
        dist = std::max(dist - tuningOf<PawnTuning>(world).pawnRadius - 0.1f, 0.0f); // const-ok: a hair before the wall
        cancelAction(world, other);
        pawn->position = pawn->position + dir * dist;
        world.physics.setTransform(pawn->mover.body, pawn->position, mealkit::Quat{});
        mealkit::sim::setMoverVelocity(world.physics, pawn->mover, {});
        world.events.push(makeEvent(EventKind::Push, static_cast<u8>(slot), pawn->position, dist, static_cast<u8>(other)));
    }
}

void decoy(World& world, u32 slot, const CharacterSet& set) {
    Decoy d;
    d.position = pawnAt(world.state, slot);
    d.direction = world.state.slots[slot].aim;
    d.speed = set.abilityAmount;
    d.expires.start(world.state.tick, set.abilityTime);
    d.owner = slot;
    world.state.decoys.create(d);
}

void toll(World& world, u32 slot, const CharacterSet& set) {
    WorldState& s = world.state;
    const Vec3 at = pawnAt(s, slot);
    for (u32 other = 0; other < s.playerCount; ++other) {
        PlayerSlot& o = s.slots[other];
        if (!isSurvivor(o) || !playerPawn(s, other)) continue;
        if (flatDistance2(pawnAt(s, other), at) <= set.abilityRange * set.abilityRange) o.exposed.start(s.tick, set.abilityTime);
    }
}

void sealNote(World& world, u32 slot, const CharacterSet& set) {
    WorldState& s = world.state;
    const Vec3 at = pawnAt(s, slot);
    const Vec3 aim = s.slots[slot].aim;
    const f32 reach2 = set.abilityRange * set.abilityRange;
    f32 best = reach2;
    u32 window = kNoSlot, barrier = kNoSlot;
    auto ahead = [&](const Vec3& c) {
        const Vec3 d = c - at;
        const f32 d2 = d.x * d.x + d.z * d.z;
        return d2 <= reach2 && (d.x * aim.x + d.z * aim.z) >= 0.5f * std::sqrt(d2) ? d2 : -1.0f; // const-ok: within 60 degrees ahead
    };
    for (u32 i = 0; i < s.windowCount; ++i)
        if (const f32 d2 = ahead(s.windows[i].center); d2 >= 0.0f && d2 < best) best = d2, window = i, barrier = kNoSlot;
    for (u32 i = 0; i < s.barrierCount; ++i)
        if (const f32 d2 = ahead(s.barriers[i].center); d2 >= 0.0f && d2 < best) best = d2, barrier = i, window = kNoSlot;
    if (window != kNoSlot) {
        s.windows[window].sealed.start(s.tick, set.abilityTime);
        world.events.push(makeEvent(EventKind::WindowSealed, static_cast<u8>(slot), s.windows[window].center, 0.0f));
    } else if (barrier != kNoSlot) {
        s.barriers[barrier].sealed.start(s.tick, set.abilityTime);
        world.events.push(makeEvent(EventKind::WindowSealed, static_cast<u8>(slot), s.barriers[barrier].center, 1.0f));
    }
}

void moveDecoys(World& world) {
    WorldState& s = world.state;
    for (auto [id, d] : s.decoys) {
        if (d.expires.ready(s.tick)) {
            s.decoys.destroy(id);
            continue;
        }
        if (d.speed <= 0.0f) continue;
        const f32 step = d.speed * world.tickDt;
        const f32 r = tuningOf<PawnTuning>(world).pawnRadius;
        mealkit::physics::RayHit hit;
        if (world.physics.castRay(d.position, d.direction * (step + r), hit) && !isPawnBody(world, hit.body)) {
            d.speed = 0.0f; // a wall: it stands there until it fades
            continue;
        }
        d.position = d.position + d.direction * step;
    }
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
        case AbilityKind::Gust: gust(world, slot, set); break;
        case AbilityKind::Decoy: decoy(world, slot, set); break;
        case AbilityKind::Toll: toll(world, slot, set); break;
        case AbilityKind::SealNote: sealNote(world, slot, set); break;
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
            if (!isSurvivor(p) || p.health == Health::Downed || scripted(p)) continue;
            const Pawn* pawn = playerPawn(s, slot);
            if (!pawn) continue;
            const f32 reach = v.radius + tuningOf<PawnTuning>(world).pawnRadius;
            const f32 dy = pawn->position.y - v.position.y;
            if (flatDistance2(pawn->position, v.position) <= reach * reach && std::fabs(dy) <= tuningOf<PawnTuning>(world).pawnHalfHeight + v.radius) caught = slot;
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
    moveDecoys(world);
}

} // namespace fusetag
