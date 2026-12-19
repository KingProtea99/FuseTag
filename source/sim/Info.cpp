// Information: who is running (a survivor moving faster than a walk, not walking, not crouching unless Shadow Step makes it a run),
// the glowing footprints running survivors leave every footprintEvery ticks (seen only by taggers for footprintLife; Lightweight
// shortens it, Hunter's Eye stretches it for that tagger; none while Shadow Step runs), and exhaustion running down while not running.
// The terror radius is a lookup (inTerrorRadius, World.cpp) for bots, the HUD and the heartbeat.
#include "sim/systems/Helpers.h"
#include "sim/Queries.h"
#include "sim/systems/Info.h"
#include "sim/systems/Match.h"
#include "sim/systems/Perks.h"
#include "sim/tuning/InfoTuning.h"
#include "sim/tuning/PerkTuning.h"
#include "sim/tuning/SpeedTuning.h"

#include <algorithm>

namespace fusetag {
namespace {

bool isRunning(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const Pawn* pawn = playerPawn(world.state, slot);
    if (!isSurvivor(p) || p.health == Health::Downed || scripted(p) || !pawn || p.walking) return false;
    if (p.crouching && p.shadow.ready(world.state.tick)) return false;
    const f32 threshold = (tuningOf<SpeedTuning>(world).walk + tuningOf<SpeedTuning>(world).survivorRun) * 0.5f * tuningOf<SpeedTuning>(world).speedScale; // const-ok: half way between walk and run
    const f32 speed2 = pawn->velocity.x * pawn->velocity.x + pawn->velocity.z * pawn->velocity.z;
    return speed2 > threshold * threshold * 0.8f; // const-ok: bots run a little slower (botSpeedScale)
}

f32 longestEye(const World& world) {
    f32 longest = 1.0f;
    for (u32 slot = 0; slot < world.state.playerCount; ++slot)
        if (const PerkKind* eye = perkOf(world, slot, PerkEffect::HuntersEye)) longest = std::max(longest, eye->amount);
    return longest;
}

} // namespace

void exhaust(World& world, u32 slot) {
    PlayerSlot& p = world.state.slots[slot];
    p.exhaust = std::max(tuningOf<InfoTuning>(world).exhaustTime.value, 1u);
    world.events.push(makeEvent(EventKind::Exhausted, static_cast<u8>(slot), pawnAt(world.state, slot), 0.0f));
}

// Dark Affinity: underground (below the ground level) or with something solid within darkRoof above
static bool underCover(const World& world, const Pawn& pawn) {
    if (pawn.position.y < tuningOf<PerkTuning>(world).darkBelow) return true;
    mealkit::physics::RayHit hit;
    return world.physics.castRay(pawn.position, Vec3{0.0f, tuningOf<PerkTuning>(world).darkRoof, 0.0f}, hit, pawn.mover.body);
}

void loudNoise(World& world, u32 slot, const Vec3& at) {
    WorldState& s = world.state;
    if (slot >= s.playerCount || !isSurvivor(s.slots[slot])) return;
    if (s.slots[slot].crouching && hasPerk(world, slot, PerkEffect::Hush)) { // Hush: crouched, no noise
        ++s.perkUses[static_cast<u32>(PerkEffect::Hush)];
        return;
    }
    NoiseSpot& n = s.noises[s.nextNoise % kMaxNoises];
    n.position = at;
    n.born = s.tick + 1;
    n.slot = slot;
    s.nextNoise = (s.nextNoise + 1) % kMaxNoises;
    world.events.push(makeEvent(EventKind::LoudNoise, static_cast<u8>(slot), at, 0.0f));
}

void updateInfo(World& world) {
    WorldState& s = world.state;
    const InfoTuning& tInfo = tuningOf<InfoTuning>(world);
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool was = p.running;
        p.running = isRunning(world, slot);
        if (p.running && !was) startedRunning(world, slot);
        p.runTicks = p.running ? p.runTicks + 1 : 0;
        // Exhaustion runs down only while not running, like DbD (docs/IMPROVEMENTS_2026-12-09c/05_BALANCE.md 3; the second round's
        // "always runs down" is undone)
        if (p.exhaust > 0 && !p.running && --p.exhaust == 0)
            world.events.push(makeEvent(EventKind::ExhaustEnd, static_cast<u8>(slot), pawnAt(s, slot), 0.0f));
        // Footprints
        const bool exposed = !p.exposed.ready(s.tick) && p.health != Health::Downed; // Toll: even walking
        if (!(p.running || exposed) || !p.shadow.ready(s.tick) || s.tick < p.nextFootprint) continue;
        const Pawn* pawn = playerPawn(s, slot);
        Footprint f;
        f.position = pawn->position - Vec3{0.0f, pawn->mover.halfHeight, 0.0f};
        f.owner = slot;
        {
            const Vec3 v = mealkit::sim::moverVelocity(world.physics, pawn->mover);
            const f32 len2 = v.x * v.x + v.z * v.z;
            f.heading = len2 > 1e-4f ? Vec3{v.x, 0.0f, v.z} * (1.0f / std::sqrt(len2)) : Vec3{p.aim.x, 0.0f, p.aim.z}; // const-ok: standing still: the aim
        }
        f.born = s.tick;
        f.life = tInfo.footprintLife.value;
        if (const PerkKind* light = perkOf(world, slot, PerkEffect::Lightweight)) {
            f.life = static_cast<u32>(static_cast<f32>(f.life) * light->amount);
            ++s.perkUses[static_cast<u32>(PerkEffect::Lightweight)]; // counted per shortened footprint (no event: too many)
        }
        if (const PerkKind* dark = perkOf(world, slot, PerkEffect::DarkAffinity); dark && underCover(world, *pawn)) {
            f.life = static_cast<u32>(static_cast<f32>(f.life) * dark->amount);
            ++s.perkUses[static_cast<u32>(PerkEffect::DarkAffinity)];
        }
        s.footprints.create(f);
        p.nextFootprint = s.tick + std::max(tInfo.footprintEvery.value, 1u);
    }
    // Footprints go when no tagger can see them any more (the longest Hunter's Eye)
    const f32 eye = longestEye(world);
    for (auto [id, f] : s.footprints) {
        const u32 base = f.born + f.life;
        const u32 last = f.born + static_cast<u32>(static_cast<f32>(f.life) * eye);
        if (s.tick == base && last > base) ++s.perkUses[static_cast<u32>(PerkEffect::HuntersEye)]; // kept longer for that tagger
        if (s.tick >= last) s.footprints.destroy(id);
    }
}

} // namespace fusetag
