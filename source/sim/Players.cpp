// Player characters: spawn, movement by role (survivors run by default, walk toggle, crouch; taggers faster, lunge and post-attack
// slowdown), the downed survivors' ghost crawl, respawn after falling, players joining and leaving mid-match. No jumping (rules v2).
#include "sim/Systems.h"

#include <algorithm>
#include <cmath>

namespace fusetag {
namespace {

// The scene's spawn points in turn, stepping aside if there are more players than points. Without spawn points: a row from the origin
Vec3 spawnPosition(const World& world, u32 index) {
    const Tuning& t = world.tuning;
    if (world.spawns.empty()) return {static_cast<f32>(index) * t.spawnSpacing, t.pawnHalfHeight, 0.0f};
    const u32 n = static_cast<u32>(world.spawns.size());
    const f32 offset = static_cast<f32>(index / n) * t.spawnSpacing;
    return world.spawns[index % n] + Vec3{offset, 0.0f, 0.0f};
}

mealkit::sim::Mover createBody(World& world, const Vec3& position, Id<Pawn> id, f32 mass) {
    mealkit::sim::MoverShape shape;
    shape.position = position;
    shape.halfHeight = world.tuning.pawnHalfHeight;
    shape.radius = world.tuning.pawnRadius;
    shape.mass = mass;
    shape.group = id.slot + 1;
    return mealkit::sim::createMover(world.physics, mealkit::sim::MoveMode::Capsule, shape, world.tuning.move);
}

// A capsule moved by the engine's movement mode (mealkit/sim/Movement.h); a downed survivor comes back as a ghost
Id<Pawn> spawnPawn(World& world, u32 player, const Vec3& position) {
    Pawn p;
    p.player = player;
    p.position = position;
    const Id<Pawn> id = world.state.pawns.create(p);
    Pawn* pawn = world.state.pawns.get(id);
    if (world.state.slots[player].health == Health::Downed) {
        pawn->ghost = true;
        pawn->mover.halfHeight = world.tuning.pawnHalfHeight;
    } else {
        const bool statue = world.state.slots[player].role == Role::Escaped;
        pawn->mover = createBody(world, position, id, statue ? world.tuning.statueMass : world.tuning.pawnMass);
    }
    return id;
}

Vec3 flatUnit(f32 x, f32 z) {
    const f32 len2 = x * x + z * z;
    if (len2 < 0.0001f) return {}; // const-ok: zero length
    const f32 inv = 1.0f / std::sqrt(len2);
    return {x * inv, 0.0f, z * inv};
}

mealkit::sim::MoveIntent intentFromInput(const GameInput& in) {
    constexpr f32 kAxis = 127.0f; // const-ok: input quantization (i8 -127..127 → -1..1)
    mealkit::sim::MoveIntent i;
    i.wish = {static_cast<f32>(in.moveX) / kAxis, 0.0f, static_cast<f32>(in.moveZ) / kAxis};
    return i;
}

bool isPawnBody(const World& world, mealkit::physics::BodyId body) {
    for (auto [id, pawn] : world.state.pawns)
        if (!pawn.ghost && pawn.mover.body == body) return true;
    return false;
}

// Downed: no physics body. The crawl moves the center along the wish, stopping at scene walls (rays; characters don't block),
// and follows the floor below (falls with gravity off a ledge)
void moveGhost(World& world, Pawn& pawn, Vec3 wish, f32 speed) {
    const Tuning& t = world.tuning;
    const f32 dt = world.tickDt;
    Vec3 step = wish * (speed * dt);
    const f32 len = mealkit::length(step);
    if (len > 0.0f) {
        mealkit::physics::RayHit hit;
        const Vec3 dir = step / len;
        const Vec3 from = pawn.position - Vec3{0.0f, pawn.mover.halfHeight * 0.5f, 0.0f}; // const-ok: low, where a crawler is
        if (world.physics.castRay(from, dir * (len + t.pawnRadius), hit) && !isPawnBody(world, hit.body)) step = {};
    }
    Vec3 at = pawn.position + step;
    f32 vy = pawn.velocity.y + t.gravity.y * dt;
    const f32 reach = pawn.mover.halfHeight + std::max(-vy * dt, 0.0f) + t.move.groundProbe;
    mealkit::physics::RayHit ground;
    if (world.physics.castRay(at, {0.0f, -reach, 0.0f}, ground) && !isPawnBody(world, ground.body)) {
        at.y = at.y - reach * ground.fraction + pawn.mover.halfHeight;
        vy = 0.0f;
        pawn.mover.grounded = 1;
    } else {
        at.y += vy * dt;
        pawn.mover.grounded = 0;
    }
    pawn.velocity = {step.x / dt, vy, step.z / dt};
    pawn.position = at;
}

} // namespace

const Pawn* playerPawn(const WorldState& state, u32 slot) {
    return slot < state.playerCount ? state.pawns.get(state.slots[slot].pawn) : nullptr;
}

void respawnPawns(World& world) {
    WorldState& s = world.state;
    for (u32 slot = 0; slot < s.playerCount; ++slot) { // player slot order
        PlayerSlot& p = s.slots[slot];
        if (!p.connected || s.pawns.alive(p.pawn) || !p.respawn.ready(s.tick)) continue;
        const Vec3 at = spawnPosition(world, slot);
        p.pawn = spawnPawn(world, slot, at);
        world.events.push(makeEvent(EventKind::Spawn, static_cast<u8>(slot), at, 0.0f));
    }
}

void respawnAll(World& world) {
    WorldState& s = world.state;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (s.pawns.alive(p.pawn)) s.pawns.destroy(p.pawn);
        p.pawn = {};
        p.respawn = {};
    }
    respawnPawns(world); // the old bodies are deleted at the end of the tick
}

void setGhost(World& world, u32 slot, bool ghost) {
    WorldState& s = world.state;
    Pawn* pawn = s.pawns.get(s.slots[slot].pawn);
    if (!pawn || pawn->ghost == ghost) return;
    pawn->ghost = ghost;
    if (ghost) {
        const f32 halfHeight = pawn->mover.halfHeight;
        mealkit::sim::destroyMover(world.physics, pawn->mover);
        pawn->mover = {};
        pawn->mover.halfHeight = halfHeight;
        pawn->mover.grounded = 1;
        pawn->velocity = {};
    } else {
        pawn->mover = createBody(world, pawn->position, s.slots[slot].pawn, world.tuning.pawnMass);
    }
}

void setStatueBody(World& world, u32 slot) {
    WorldState& s = world.state;
    Pawn* pawn = s.pawns.get(s.slots[slot].pawn);
    if (!pawn) return;
    if (!pawn->ghost) mealkit::sim::destroyMover(world.physics, pawn->mover);
    pawn->ghost = false;
    pawn->mover = createBody(world, pawn->position, s.slots[slot].pawn, world.tuning.statueMass);
}

void movePawns(World& world) {
    const bool playing = matchPlaying(world); // during countdown and after the end, stand and wait
    const Tuning& t = world.tuning;
    WorldState& s = world.state;
    u32 pathBudget = t.botPathsPerTick;
    for (auto [id, pawn] : s.pawns) { // Pawn slot order
        const u32 slot = pawn.player;
        PlayerSlot& p = s.slots[slot];
        mealkit::sim::MoveIntent intent;
        const bool bot = botDriven(world, slot);
        if (!bot) p.botButtons = 0;
        if (playing && p.connected) { // statues (escaped) keep moving
            if (bot) {
                intent = botIntent(world, slot, pawn, pathBudget); // also sets botButtons and aim
            } else {
                const GameInput& in = world.inputs[slot];
                intent = intentFromInput(in);
                const Vec3 aim = flatUnit(static_cast<f32>(in.aimX), static_cast<f32>(in.aimZ));
                if (mealkit::lengthSq(aim) > 0.0f) p.aim = aim;
            }
        }
        const u8 buttons = heldButtons(world, slot);
        // Survivors walk (quiet) unless the run button is held; bots always run (they are never quiet on purpose)
        p.walking = p.role == Role::Survivor && !bot && (buttons & kButtonRun) == 0;
        p.crouching = (buttons & kButtonCrouch) != 0 && p.role == Role::Survivor;
        if (scripted(p) || hidden(p)) continue; // the body follows a script (sim/Windows.cpp) or sits in a cabinet
        // Standing still: held or stunned players, and hold interactions except grabbing and kicking (those may move: keeping up
        // with a crawler; leaving the range cancels)
        if (frozen(s, slot) || (p.action != Action::None && p.action != Action::Grab && p.action != Action::Kick)) intent.wish = {};
        if (!p.rooted.ready(s.tick)) intent.wish = {}; // Vine Snare

        f32 speed = t.survivorRun;
        if (p.role == Role::Tagger) {
            speed = t.taggerSpeed;
            if (p.lunge > 0) {
                speed *= t.lungeSpeed;
                intent.wish = p.aim; // a lunge goes straight where the tagger looks
            } else if (!p.attackCooldown.ready(s.tick)) {
                speed *= t.cooldownSpeed;
            }
        } else if (p.role == Role::Escaped) {
            speed = t.statueSpeed;
        } else if (p.health == Health::Downed) {
            speed = t.crawl;
        } else {
            if (p.crouching) speed = p.shadow.ready(s.tick) ? t.crouch : t.survivorRun; // Shadow Step: crouched at run speed
            else if (p.walking) speed = t.walk;
            speed *= perkSpeed(world, slot) * frostSlow(s, slot);
            if (!p.hitBoost.ready(s.tick)) speed *= t.hitBoostMul;
            if (!p.boost.ready(s.tick)) speed *= t.escapeBoost;
        }
        if (bot) speed *= t.botSpeedScale;
        speed *= ruleSpeed(s, slot); // rule zones and timers (sim/Rules.cpp)
        if (pawn.ghost) {
            moveGhost(world, pawn, intent.wish, speed);
            continue;
        }
        intent.jump = false; // no jumping in rules v2
        mealkit::sim::move(world.physics, pawn.mover, intent, t.move, speed / std::max(t.move.speed, 0.01f), t.gravity, world.tickDt); // const-ok: no divide by zero
    }
}

void removeFallenPawns(World& world) {
    WorldState& s = world.state;
    for (auto [id, pawn] : s.pawns) {
        if (pawn.position.y >= world.tuning.fallHeight) continue;
        PlayerSlot& slot = s.slots[pawn.player];
        cancelAction(world, pawn.player);
        slot.pawn = {};
        slot.respawn.start(s.tick, world.tuning.respawn);
        world.events.push(makeEvent(EventKind::Fall, static_cast<u8>(pawn.player), pawn.position, 0.0f));
        s.pawns.destroy(id); // the body is deleted at the end of the tick (World::step)
    }
}

void sensePawns(World& world) {
    const Tuning& t = world.tuning;
    for (auto [id, pawn] : world.state.pawns) {
        if (pawn.ghost) continue; // moved directly by moveGhost
        const bool wasAir = pawn.mover.grounded == 0;
        mealkit::sim::senseMover(world.physics, pawn.mover, t.move, pawn.position, pawn.velocity);
        if (pawn.mover.grounded == 0) {
            pawn.fallSpeed = std::max(pawn.fallSpeed, -pawn.velocity.y);
            continue;
        }
        if (wasAir && pawn.fallSpeed >= t.landSpeed)
            world.events.push(makeEvent(EventKind::Land, static_cast<u8>(pawn.player), pawn.position, pawn.fallSpeed));
        if (wasAir && pawn.fallSpeed > 0.0f) landed(world, pawn.player, pawn.fallSpeed); // Breakfall
        pawn.fallSpeed = 0.0f;
    }
}

// Someone joined or left mid-match. A leaving person's seat is taken over by a bot (character, role and state stay);
// a joining person takes their seat back, or a new seat that starts as a healthy survivor
void setPresence(World& world, const mealkit::sim::Presence& presence) {
    WorldState& s = world.state;
    if (presence.player >= mealkit::session::kMaxPlayers) return;
    PlayerSlot& slot = s.slots[presence.player];
    if (!presence.connected) {
        slot.bot = true;
        return;
    }
    slot.bot = false;
    s.humanCount = std::max(s.humanCount, presence.player + 1u);
    if (presence.player >= s.playerCount) {
        s.playerCount = presence.player + 1u;
        slot.connected = true;
        Loadout l;
        if (presence.readLoadout(l)) slot.setId = l.set < world.tables.sets.size() ? l.set : 0u;
    }
}

} // namespace fusetag
