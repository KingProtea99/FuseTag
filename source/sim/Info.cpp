// Information: who is running (a survivor moving faster than a walk, not walking, not crouching unless Shadow Step makes it a run),
// the glowing footprints running survivors leave every footprintEvery ticks (seen only by taggers for footprintLife; Lightweight
// shortens it, Hunter's Eye stretches it for that tagger; none while Shadow Step runs), and exhaustion running down while not running.
// The terror radius is a lookup (inTerrorRadius, World.cpp) for bots, the HUD and the heartbeat.
#include "sim/Systems.h"

#include <algorithm>

namespace fusetag {
namespace {

bool isRunning(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const Pawn* pawn = playerPawn(world.state, slot);
    if (!isSurvivor(p) || p.health == Health::Downed || hidden(p) || scripted(p) || !pawn || p.walking) return false;
    if (p.crouching && p.shadow.ready(world.state.tick)) return false;
    const f32 threshold = (world.tuning.walk + world.tuning.survivorRun) * 0.5f; // const-ok: half way between walk and run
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
    p.exhaust = std::max(world.tuning.exhaustTime.value, 1u);
    world.events.push(makeEvent(EventKind::Exhausted, static_cast<u8>(slot), pawnAt(world.state, slot), 0.0f));
}

void updateInfo(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool was = p.running;
        p.running = isRunning(world, slot);
        if (p.running && !was) startedRunning(world, slot);
        // Exhaustion doesn't recover while running
        if (p.exhaust > 0 && !p.running && --p.exhaust == 0)
            world.events.push(makeEvent(EventKind::ExhaustEnd, static_cast<u8>(slot), pawnAt(s, slot), 0.0f));
        // Footprints
        if (!p.running || !p.shadow.ready(s.tick) || s.tick < p.nextFootprint) continue;
        const Pawn* pawn = playerPawn(s, slot);
        Footprint f;
        f.position = pawn->position - Vec3{0.0f, pawn->mover.halfHeight, 0.0f};
        f.owner = slot;
        f.born = s.tick;
        f.life = t.footprintLife.value;
        if (const PerkKind* light = perkOf(world, slot, PerkEffect::Lightweight)) {
            f.life = static_cast<u32>(static_cast<f32>(f.life) * light->amount);
            ++s.perkUses[static_cast<u32>(PerkEffect::Lightweight)]; // counted per shortened footprint (no event: too many)
        }
        s.footprints.create(f);
        p.nextFootprint = s.tick + std::max(t.footprintEvery.value, 1u);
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
