// Player characters: spawn, movement by role (survivors run by default, walk toggle, crouch; taggers faster, lunge and post-attack
// slowdown), respawn after falling, players joining and leaving mid-match. No jumping (rules v2).
// Bodies: a standing character is a floating capsule. A downed survivor, or one knocked over by a push or a hit (PlayerSlot::knocked), is an
// active ragdoll (the engine's Ragdoll movement mode kept limp): it flies, tumbles and is shoved by others, and a downed one crawls by
// dragging its parts along. When the knock ends or the survivor recovers it stands up as a capsule again on the floor under its pelvis.
// Vaulting and passing a barrier take the body out of physics (ghost) for a script.
#include "sim/systems/Abilities.h"
#include "sim/Queries.h"
#include "sim/systems/Bots.h"
#include "sim/systems/Health.h"
#include "sim/systems/Match.h"
#include "sim/systems/Perks.h"
#include "sim/systems/Players.h"
#include "sim/systems/Rules.h"
#include "sim/tuning/AttackTuning.h"
#include "sim/tuning/BloodlustTuning.h"
#include "sim/tuning/BotTuning.h"
#include "sim/tuning/EngineTuning.h"
#include "sim/tuning/EscapeTuning.h"
#include "sim/tuning/KnockTuning.h"
#include "sim/tuning/PawnTuning.h"
#include "sim/tuning/SpeedTuning.h"
#include "sim/tuning/SwapTuning.h"

#include <algorithm>
#include <cmath>

namespace fusetag {
namespace {

// The scene's spawn points in turn, stepping aside if there are more players than points. The points are spread over the map, and each
// round everyone moves on by spawnRoundStep points, so nobody starts in the same corner every round. Without spawn points: a row from the origin
Vec3 spawnPosition(const World& world, u32 index) {
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    if (world.spawns.empty()) return {static_cast<f32>(index) * tPawn.spawnSpacing, tPawn.pawnHalfHeight, 0.0f};
    const u32 n = static_cast<u32>(world.spawns.size());
    const f32 offset = static_cast<f32>(index / n) * tPawn.spawnSpacing;
    const u32 turn = world.state.flow.round * tPawn.spawnRoundStep;
    return world.spawns[(index + turn) % n] + Vec3{offset, 0.0f, 0.0f};
}

mealkit::sim::Mover createBody(World& world, const Vec3& position, Id<Pawn> id, f32 mass) {
    mealkit::sim::MoverShape shape;
    shape.position = position;
    shape.halfHeight = tuningOf<PawnTuning>(world).pawnHalfHeight;
    shape.radius = tuningOf<PawnTuning>(world).pawnRadius;
    shape.mass = mass;
    shape.group = id.slot + 1;
    // Floating (docs/IMPROVEMENTS_2026-12-09c/03_CHARACTER.md 4): the capsule hovers on a spring over a ray, so it stands still on a slope
    // (a resting rigid capsule slid down) and rides over small bumps; the character's feet float under it anyway
    return mealkit::sim::createMover(world.physics, mealkit::sim::MoveMode::Floating, shape, tuningOf<mealkit::sim::MoveTuning>(world));
}

// The limp ragdoll of a character standing with its capsule center at `center` (the parts start in the rest pose)
mealkit::sim::Mover createRagdoll(World& world, const Vec3& center, Id<Pawn> id) {
    mealkit::sim::MoverShape shape;
    shape.halfHeight = tuningOf<KnockTuning>(world).ragdollHeight * 0.5f; // const-ok: half
    shape.position = center + Vec3{0.0f, shape.halfHeight - tuningOf<PawnTuning>(world).pawnHalfHeight, 0.0f}; // the same feet
    shape.radius = tuningOf<PawnTuning>(world).pawnRadius;
    shape.mass = tuningOf<PawnTuning>(world).pawnMass;
    shape.group = id.slot + 1; // the parts ignore each other, nothing else
    mealkit::sim::Mover m = mealkit::sim::createMover(world.physics, mealkit::sim::MoveMode::Ragdoll, shape, tuningOf<mealkit::sim::MoveTuning>(world));
    m.ragdoll.limpTicks = 2; // const-ok: limp from the first tick (kept up while it should stay down)
    return m;
}

bool wantsLimp(const WorldState& s, u32 slot) {
    const PlayerSlot& p = s.slots[slot];
    return (p.role == Role::Survivor && p.health == Health::Downed) || !p.knocked.ready(s.tick);
}

// The body the slot's state asks for (a capsule, or the ragdoll while downed or knocked), at `center`, keeping `velocity`
void makeBody(World& world, u32 slot, Pawn& pawn, const Vec3& center, const Vec3& velocity) {
    const Id<Pawn> id = world.state.slots[slot].pawn;
    pawn.limp = wantsLimp(world.state, slot);
    if (pawn.limp) {
        pawn.mover = createRagdoll(world, center, id);
        mealkit::sim::addRagdollVelocity(world.physics, pawn.mover.ragdoll, velocity);
    } else {
        const bool statue = world.state.slots[slot].role == Role::Escaped;
        pawn.mover = createBody(world, center, id, statue ? tuningOf<EscapeTuning>(world).statueMass : tuningOf<PawnTuning>(world).pawnMass);
        mealkit::sim::setMoverVelocity(world.physics, pawn.mover, velocity);
    }
}

// Where a lying ragdoll stands up: on the floor under its pelvis (the capsule floating floatHeight over it)
Vec3 standUpCenter(const World& world, const Pawn& pawn) {
    const mealkit::sim::Ragdoll& r = pawn.mover.ragdoll;
    const Vec3 pelvis = r.partPositions[0];
    const f32 reach = tuningOf<PawnTuning>(world).pawnHalfHeight * 2.0f; // const-ok: a body's height below the pelvis
    mealkit::physics::RayHit hit;
    if (!world.physics.castRay(pelvis, {0.0f, -reach, 0.0f}, hit, pawn.mover.body, r.group)) return pawn.position;
    return {pelvis.x, pelvis.y - reach * hit.fraction + tuningOf<PawnTuning>(world).pawnHalfHeight + tuningOf<mealkit::sim::MoveTuning>(world).floatHeight, pelvis.z};
}

// A downed survivor drags itself along the floor: every part is steered toward the wish at the crawl speed (the limbs trail behind)
void crawl(World& world, Pawn& pawn, Vec3 wish, f32 speed) {
    const mealkit::sim::MoveTuning& tMove = tuningOf<mealkit::sim::MoveTuning>(world);
    if (mealkit::lengthSq(wish) < 1e-4f || pawn.mover.groundGap <= -1.0f) return; // const-ok: no wish / in the air
    const Vec3 v = world.physics.linearVelocity(pawn.mover.body);
    const f32 k = std::min(1.0f, tMove.groundAccel * world.tickDt);
    mealkit::sim::addRagdollVelocity(world.physics, pawn.mover.ragdoll, Vec3{(wish.x * speed - v.x) * k, 0.0f, (wish.z * speed - v.z) * k});
}

// A capsule moved by the engine's movement mode (mealkit/sim/Movement.h); a downed survivor comes back as a ragdoll
Id<Pawn> spawnPawn(World& world, u32 player, const Vec3& position) {
    Pawn p;
    p.player = player;
    p.position = position;
    const Id<Pawn> id = world.state.pawns.create(p);
    world.state.slots[player].pawn = id;
    makeBody(world, player, *world.state.pawns.get(id), position, {});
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

} // namespace

bool wading(const World& world, Vec3 center) {
    const Vec3 feet = center - Vec3{0.0f, tuningOf<PawnTuning>(world).pawnHalfHeight, 0.0f};
    for (const World::WaterBox& w : world.waters)
        if (feet.x >= w.min.x && feet.x <= w.max.x && feet.z >= w.min.z && feet.z <= w.max.z && feet.y >= w.min.y &&
            feet.y <= w.max.y - tuningOf<PawnTuning>(world).waterDepth)
            return true;
    return false;
}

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
        const f32 halfHeight = tuningOf<PawnTuning>(world).pawnHalfHeight;
        mealkit::sim::destroyMover(world.physics, pawn->mover);
        pawn->mover = {};
        pawn->mover.halfHeight = halfHeight;
        pawn->mover.grounded = 1;
        pawn->velocity = {};
        pawn->limp = false;
    } else {
        makeBody(world, slot, *pawn, pawn->position, {});
    }
}

void refreshBody(World& world, u32 slot) {
    WorldState& s = world.state;
    Pawn* pawn = s.pawns.get(s.slots[slot].pawn);
    if (!pawn || pawn->ghost || pawn->limp == wantsLimp(s, slot)) return;
    if (s.slots[slot].role == Role::Escaped) return; // statues keep their own capsule (setStatueBody)
    const Vec3 v = mealkit::sim::moverVelocity(world.physics, pawn->mover);
    const Vec3 center = pawn->limp ? standUpCenter(world, *pawn) : pawn->position;
    mealkit::sim::destroyMover(world.physics, pawn->mover);
    makeBody(world, slot, *pawn, center, pawn->limp ? Vec3{} : v); // standing up starts still; falling over keeps the motion
}

void knock(World& world, u32 slot, u32 ticks, const Vec3& impulse) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    if (!isSurvivor(p) || scripted(p)) return;
    if (p.knocked.ready(s.tick) || p.knocked.remaining(s.tick) < ticks) p.knocked.start(s.tick, ticks);
    cancelAction(world, slot); // a knock stops stirring and gate opening (progress kept)
    refreshBody(world, slot);
    Pawn* pawn = s.pawns.get(p.pawn);
    if (!pawn || !pawn->limp) return;
    mealkit::sim::knockRagdoll(world.physics, pawn->mover, ticks + 1u, impulse);
    world.events.push(makeEvent(EventKind::Knocked, static_cast<u8>(slot), pawn->position, mealkit::length(impulse)));
}

void setStatueBody(World& world, u32 slot) {
    WorldState& s = world.state;
    Pawn* pawn = s.pawns.get(s.slots[slot].pawn);
    if (!pawn) return;
    if (!pawn->ghost) mealkit::sim::destroyMover(world.physics, pawn->mover);
    pawn->ghost = false;
    pawn->limp = false;
    pawn->mover = createBody(world, pawn->position, s.slots[slot].pawn, tuningOf<EscapeTuning>(world).statueMass);
}

void movePawns(World& world) {
    const bool playing = matchPlaying(world); // during countdown and after the end, stand and wait
    const AttackTuning& tAttack = tuningOf<AttackTuning>(world);
    const BloodlustTuning& tBloodlust = tuningOf<BloodlustTuning>(world);
    const BotTuning& tBot = tuningOf<BotTuning>(world);
    const mealkit::sim::MoveTuning& tMove = tuningOf<mealkit::sim::MoveTuning>(world);
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    const SpeedTuning& tSpeed = tuningOf<SpeedTuning>(world);
    const SwapTuning& tSwap = tuningOf<SwapTuning>(world);
    WorldState& s = world.state;
    u32 pathBudget = tBot.botPathsPerTick;
    for (auto [id, pawn] : s.pawns) { // Pawn slot order
        const u32 slot = pawn.player;
        PlayerSlot& p = s.slots[slot];
        refreshBody(world, slot); // a knock that ended stands up; recovered from downed stands up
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
        if (scripted(p)) continue; // the body follows a script (sim/Windows.cpp)
        // Standing still: held or stunned players, and hold interactions except grabbing and kicking (those may move: keeping up
        // with a crawler; leaving the range cancels)
        if (frozen(s, slot) || (p.action != Action::None && p.action != Action::Grab && p.action != Action::Kick)) intent.wish = {};
        if (!p.rooted.ready(s.tick)) intent.wish = {}; // Vine Snare

        f32 speed = tSpeed.survivorRun;
        if (p.role == Role::Tagger) {
            speed = tSpeed.taggerSpeed;
            if (p.lunge > 0) {
                speed *= tAttack.lungeSpeed;
                intent.wish = p.aim; // a lunge goes straight where the tagger looks
            } else if (!p.attackCooldown.ready(s.tick)) {
                speed *= tAttack.cooldownSpeed;
            }
            speed *= perkSpeed(world, slot) * (1.0f + tBloodlust.bloodlustStep * static_cast<f32>(p.bloodlust)); // Pursuer, bloodlust
        } else if (p.role == Role::Escaped) {
            speed = tSpeed.statueSpeed;
        } else if (p.health == Health::Downed) {
            speed = tSpeed.crawl;
        } else {
            if (p.crouching) speed = p.shadow.ready(s.tick) ? tSpeed.crouch : tSpeed.survivorRun; // Shadow Step: crouched at run speed
            else if (p.walking) speed = tSpeed.walk;
            speed *= perkSpeed(world, slot) * frostSlow(s, slot);
            if (!p.hitBoost.ready(s.tick)) speed *= tAttack.hitBoostMul;
            if (!p.boost.ready(s.tick)) speed *= tSwap.escapeBoost;
        }
        if (p.role != Role::Escaped && wading(world, pawn.position)) speed *= tPawn.waterSpeed;
        speed *= tSpeed.speedScale;
        if (bot) speed *= tBot.botSpeedScale;
        speed *= ruleSpeed(s, slot); // rule zones and timers (sim/Rules.cpp)
        if (pawn.ghost) continue; // out of physics (no body)
        if (pawn.limp) { // downed or knocked: a limp ragdoll; only the downed crawl
            mealkit::sim::Ragdoll& r = pawn.mover.ragdoll;
            r.limpTicks = std::max(r.limpTicks, 2u); // const-ok: stays limp while it should (move() counts one down)
            mealkit::sim::move(world.physics, pawn.mover, {}, tMove, 1.0f, tPawn.gravity, world.tickDt);
            if (p.knocked.ready(s.tick)) crawl(world, pawn, intent.wish, speed);
            continue;
        }
        intent.jump = false; // no jumping in rules v2
        mealkit::sim::move(world.physics, pawn.mover, intent, tMove, speed / std::max(tMove.speed, 0.01f), tPawn.gravity, world.tickDt); // const-ok: no divide by zero
    }
}

void removeFallenPawns(World& world) {
    WorldState& s = world.state;
    for (auto [id, pawn] : s.pawns) {
        if (pawn.position.y >= tuningOf<PawnTuning>(world).fallHeight) continue;
        PlayerSlot& slot = s.slots[pawn.player];
        cancelAction(world, pawn.player);
        slot.pawn = {};
        slot.respawn.start(s.tick, tuningOf<PawnTuning>(world).respawn);
        world.events.push(makeEvent(EventKind::Fall, static_cast<u8>(pawn.player), pawn.position, 0.0f));
        s.pawns.destroy(id); // the body is deleted at the end of the tick (World::step)
    }
}

void sensePawns(World& world) {
    const mealkit::sim::MoveTuning& tMove = tuningOf<mealkit::sim::MoveTuning>(world);
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    for (auto [id, pawn] : world.state.pawns) {
        if (pawn.ghost) continue; // no body: the script moves it
        if (pawn.limp) { // the ragdoll: position = a standing capsule's center over the floor under the pelvis (rules measure from there)
            mealkit::sim::senseMover(world.physics, pawn.mover, tMove, pawn.position, pawn.velocity);
            pawn.position = standUpCenter(world, pawn); // the same height a standing capsule floats at
            pawn.fallSpeed = 0.0f;
            continue;
        }
        const bool wasAir = pawn.mover.grounded == 0;
        mealkit::sim::senseMover(world.physics, pawn.mover, tMove, pawn.position, pawn.velocity);
        if (pawn.mover.grounded == 0) {
            pawn.fallSpeed = std::max(pawn.fallSpeed, -pawn.velocity.y);
            continue;
        }
        if (wasAir && pawn.fallSpeed >= tPawn.landSpeed)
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
