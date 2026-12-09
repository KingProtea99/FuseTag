// Herbs: each survivor form needs three (tables/sets.table). A survivor presses interact within gatherRange of a source of a herb they
// need and don't have and starts that herb's mission (docs/IMPROVEMENTS_2026-12-09b.md 4.1): a minigame on their own screen that ends
// in a HerbMission command. They stand still meanwhile; moving, the ability button, a hit or herbMissionMax without a result cancels.
// A success herbMissionMin or more after the start gives the herb; a fail is a loud noise and herbFailStun of standing frozen. Bots
// finish their mission in gatherTime inside the simulation. Each herb taken leaves the source's stock and comes back `respawn` later (one timer per missing herb).
// A grabbed survivor drops their herbs on the spot (Tag.cpp → dropHerbs). Only survivors who need a dropped herb pick it up (by
// touching it); one nobody picks up within droppedHerbLife goes back to its source's stock.
#include "sim/Systems.h"

#include "mealkit/core/DetMath.h"

#include <algorithm>

namespace fusetag {
namespace {

bool wantsHerb(const World& world, u32 slot, u32 herb) {
    const PlayerSlot& p = world.state.slots[slot];
    const u8 bit = static_cast<u8>(1u << herb);
    return (neededHerbs(world, slot) & bit) != 0 && (p.herbs & bit) == 0;
}

bool canGather(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    return isSurvivor(p) && p.health != Health::Downed && !hidden(p) && !scripted(p) && playerPawn(world.state, slot);
}

bool inGatherRange(const World& world, u32 slot, u32 spot) {
    const Pawn* pawn = playerPawn(world.state, slot);
    const f32 r = world.tuning.gatherRange;
    return pawn && spot < world.state.herbSpotCount && flatDistance2(pawn->position, world.state.herbSpots[spot].position) <= r * r &&
           sameFloor(world, *pawn, world.state.herbSpots[spot].position.y);
}

// The nearest source in reach with stock of a herb the slot needs (kNoSlot if none)
u32 gatherTarget(const World& world, u32 slot) {
    const WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    u32 best = kNoSlot;
    f32 bestD2 = world.tuning.gatherRange * world.tuning.gatherRange;
    for (u32 i = 0; i < s.herbSpotCount; ++i) {
        const HerbSpot& spot = s.herbSpots[i];
        if (spot.stock == 0 || !wantsHerb(world, slot, spot.herb) || !sameFloor(world, *pawn, spot.position.y)) continue;
        const f32 d2 = flatDistance2(spot.position, pawn->position);
        if (d2 <= bestD2 && (best == kNoSlot || d2 < bestD2)) best = i, bestD2 = d2;
    }
    return best;
}

void takeFromStock(World& world, u32 spotIndex) {
    WorldState& s = world.state;
    HerbSpot& spot = s.herbSpots[spotIndex];
    if (spot.stock == 0) return;
    --spot.stock;
    for (u32 k = 0; k < kMaxStock; ++k)
        if (spot.refillAt[k] == 0) {
            spot.refillAt[k] = s.tick + std::max(spot.respawn, 1u);
            break;
        }
}

void refillSources(World& world) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.herbSpotCount; ++i) {
        HerbSpot& spot = s.herbSpots[i];
        for (u32 k = 0; k < kMaxStock; ++k) {
            if (spot.refillAt[k] == 0 || s.tick < spot.refillAt[k]) continue;
            spot.refillAt[k] = 0;
            if (spot.stock >= spot.maxStock) continue;
            ++spot.stock;
            world.events.push(makeEvent(EventKind::StockBack, kNoPlayer, spot.position, static_cast<f32>(spot.herb)));
        }
    }
}

void giveHerb(World& world, u32 slot, u32 spotIndex) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    HerbSpot& spot = s.herbSpots[spotIndex];
    takeFromStock(world, spotIndex);
    p.herbs |= static_cast<u8>(1u << spot.herb);
    ++p.gathered;
    p.action = Action::None; // done: no stop event
    p.actionTarget = kNoSlot;
    p.actionTicks = 0;
    world.events.push(makeEvent(EventKind::HerbGathered, static_cast<u8>(slot), spot.position, static_cast<f32>(spot.herb)));
}

void gather(World& world) {
    WorldState& s = world.state;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool bot = botDriven(world, slot);
        const u8 buttons = heldButtons(world, slot);
        if (p.action == Action::Gather) {
            const u32 i = p.actionTarget;
            const GameInput& in = world.inputs[slot];
            const bool walked = !bot && (in.moveX != 0 || in.moveZ != 0);
            if (walked || (buttons & kButtonSecondary) != 0 || !canGather(world, slot) || !inGatherRange(world, slot, i) ||
                s.herbSpots[i].stock == 0 || !wantsHerb(world, slot, s.herbSpots[i].herb) || p.actionTicks >= world.tuning.herbMissionMax.value) {
                cancelAction(world, slot);
                continue;
            }
            p.actionTicks += hasteTick(world, slot) ? 2u : 1u;
            if (bot && p.actionTicks >= world.tuning.gatherTime.value) giveHerb(world, slot, i); // bots don't play the minigame
            continue;
        }
        if (p.action != Action::None || (buttons & kButtonPrimary) == 0 || !canGather(world, slot) || frozen(s, slot)) continue;
        const u32 target = gatherTarget(world, slot);
        if (target == kNoSlot) continue;
        p.action = Action::Gather;
        p.actionTarget = target;
        p.actionTicks = 0;
        world.events.push(makeEvent(EventKind::GatherStart, static_cast<u8>(slot), s.herbSpots[target].position,
                                    static_cast<f32>(s.herbSpots[target].herb)));
    }
}

void updateDropped(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    for (auto [id, herb] : s.dropped) {
        if (herb.expires.ready(s.tick)) { // back to its source
            if (herb.source < s.herbSpotCount) {
                HerbSpot& spot = s.herbSpots[herb.source];
                spot.stock = std::min(spot.stock + 1u, spot.maxStock);
            }
            world.events.push(makeEvent(EventKind::HerbReturned, kNoPlayer, herb.position, static_cast<f32>(herb.herb)));
            s.dropped.destroy(id);
            continue;
        }
        for (u32 slot = 0; slot < s.playerCount; ++slot) { // the first slot in reach that needs it
            if (!canGather(world, slot) || !wantsHerb(world, slot, herb.herb)) continue;
            const Pawn* pawn = playerPawn(s, slot);
            const f32 feetY = pawn->position.y - pawn->mover.halfHeight;
            const f32 dy = herb.position.y - feetY;
            if (dy > t.attackHeight || -dy > t.attackHeight) continue;
            if (flatDistance2(herb.position, pawn->position) > t.pickupRange * t.pickupRange) continue;
            s.slots[slot].herbs |= static_cast<u8>(1u << herb.herb);
            world.events.push(makeEvent(EventKind::HerbPickup, static_cast<u8>(slot), herb.position, static_cast<f32>(herb.herb)));
            s.dropped.destroy(id);
            break;
        }
    }
}

} // namespace

u32 herbSourceOf(const World& world, u32 herb) {
    for (u32 i = 0; i < world.state.herbSpotCount; ++i)
        if (world.state.herbSpots[i].herb == herb) return i;
    return kNoSlot;
}

void dropHerbs(World& world, u32 slot) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    const Pawn* pawn = playerPawn(s, slot);
    if (p.herbs == 0) return;
    Vec3 feet = pawn ? pawn->position - Vec3{0.0f, pawn->mover.halfHeight, 0.0f} : Vec3{};
    u32 n = 0;
    for (u32 herb = 0; herb < 8; ++herb) { // const-ok: bits in a u8
        if ((p.herbs & (1u << herb)) == 0) continue;
        const f32 angle = static_cast<f32>(n++) * (mealkit::kDetPi * 2.0f / 3.0f); // const-ok: three around the feet
        DroppedHerb d;
        // Spread around the feet, but never into a wall (a herb inside a solid could not be picked up): a knee-high ray out to
        // the spot, stopped short of anything it hits by the pawn radius
        Vec3 out = Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * world.tuning.dropSpread;
        const Vec3 knee = feet + Vec3{0.0f, world.tuning.nav.stepHeight, 0.0f};
        mealkit::physics::RayHit hit;
        if (world.physics.castRay(knee, out, hit, pawn ? pawn->mover.body : mealkit::physics::kInvalidBody))
            out = out * std::max(0.0f, hit.fraction - world.tuning.pawnRadius / world.tuning.dropSpread);
        d.position = feet + out;
        d.herb = herb;
        d.source = herbSourceOf(world, herb);
        d.expires.start(s.tick, world.tuning.droppedHerbLife);
        s.dropped.create(d);
        world.events.push(makeEvent(EventKind::HerbDropped, static_cast<u8>(slot), d.position, static_cast<f32>(herb)));
    }
    p.herbs = 0;
}

void updateGathering(World& world) {
    if (!matchPlaying(world)) return;
    refillSources(world);
    gather(world);
    updateDropped(world);
}

void herbMissionDone(World& world, u32 slot, u32 source, bool success) {
    WorldState& s = world.state;
    if (slot >= s.playerCount) return;
    PlayerSlot& p = s.slots[slot];
    if (p.action != Action::Gather || p.actionTarget != source || source >= s.herbSpotCount) return; // stale (cancelled, hit ...)
    if (!success) {
        const Vec3 at = s.herbSpots[source].position;
        cancelAction(world, slot); // GatherStop
        p.stunned.start(s.tick, world.tuning.herbFailStun);
        if (hasPerk(world, slot, PerkEffect::QuietPouch)) perkUsed(world, slot, PerkEffect::QuietPouch);
        else loudNoise(world, slot, at);
        return;
    }
    if (p.actionTicks < world.tuning.herbMissionMin.value || s.herbSpots[source].stock == 0) return; // too quick: keep playing
    giveHerb(world, slot, source);
}

u32 gatherQuery(const World& world, u32 slot) { return canGather(world, slot) ? gatherTarget(world, slot) : kNoSlot; }

} // namespace fusetag
