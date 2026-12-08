// Survivor states: healthy → (hit) vulnerable → (hit) downed. Each state recovers on its own timer: downed → vulnerable after
// downedToVulnerable, vulnerable → healthy after vulnerableToHealthy; a hit sets the new state's full timer (the "reset").
// Another survivor holding interact next to an injured one makes the timer run healMultiplier times as fast (more healers don't add).
// A downed survivor crawls as a ghost body (sim/Players.cpp) and can't interact.
#include "sim/Systems.h"

namespace fusetag {
namespace {

// The nearest injured survivor (vulnerable or downed) within healRange of the healer, kNoSlot if none
u32 healTarget(const World& world, u32 healer) {
    const WorldState& s = world.state;
    const Pawn* me = playerPawn(s, healer);
    if (!me) return kNoSlot;
    u32 best = kNoSlot;
    f32 bestD2 = world.tuning.healRange * world.tuning.healRange;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        const PlayerSlot& p = s.slots[slot];
        if (slot == healer || !isSurvivor(p) || p.health == Health::Healthy || hidden(p)) continue;
        const Pawn* other = playerPawn(s, slot);
        if (!other || !sameFloor(world, *me, *other)) continue;
        const f32 d2 = flatDistance2(other->position, me->position);
        if (d2 < bestD2) best = slot, bestD2 = d2;
    }
    return best;
}

bool canHeal(const World& world, u32 healer, u32 target) {
    const WorldState& s = world.state;
    if (target >= s.playerCount) return false;
    const PlayerSlot& p = s.slots[target];
    const Pawn* a = playerPawn(s, healer);
    const Pawn* b = playerPawn(s, target);
    const f32 r = world.tuning.healRange;
    return isSurvivor(p) && p.health != Health::Healthy && !hidden(p) && a && b && flatDistance2(a->position, b->position) <= r * r && sameFloor(world, *a, *b);
}

} // namespace

void cancelAction(World& world, u32 slot) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    if (p.action == Action::None) return;
    if (scripted(p)) { // a vault or a barrier pass can't stop half way: it lands now
        finishScriptedMove(world, slot);
        return;
    }
    bool event = true;
    EventKind kind = EventKind::GrabCancel;
    switch (p.action) {
    case Action::Heal: kind = EventKind::HealEnd; break;
    case Action::Gather: kind = EventKind::GatherStop; break;
    case Action::Stir:
        kind = EventKind::StirStop;
        stopStirring(world, slot);
        break;
    case Action::Kick: kind = EventKind::KickStop; break;
    case Action::Enter:
    case Action::Leave:
    case Action::Open:
        if (p.actionTarget < s.cabinetCount && s.cabinets[p.actionTarget].user == slot) s.cabinets[p.actionTarget].user = kNoSlot;
        event = false;
        break;
    case Action::Raise:
    case Action::Break:
        if (p.actionTarget < s.barrierCount && s.barriers[p.actionTarget].user == slot) s.barriers[p.actionTarget].user = kNoSlot;
        event = false;
        break;
    case Action::Grab:
    case Action::Vault:
    case Action::Pass:
    case Action::None: break;
    }
    const u32 target = p.actionTarget;
    if (event)
        world.events.push(makeEvent(kind, static_cast<u8>(slot), pawnAt(s, slot), 0.0f,
                                    target < s.playerCount ? static_cast<u8>(target) : kNoPlayer));
    p.action = Action::None;
    p.actionTarget = kNoSlot;
    p.actionTicks = 0;
}

void setHealth(World& world, u32 slot, Health health) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    PlayerSlot& p = s.slots[slot];
    p.health = health;
    p.recover = health == Health::Downed ? t.downedToVulnerable.value : health == Health::Vulnerable ? t.vulnerableToHealthy.value : 0u;
    if (health == Health::Downed) cancelAction(world, slot); // can't interact while downed
    setGhost(world, slot, health == Health::Downed);
}

void updateHealing(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool able = isSurvivor(p) && p.health != Health::Downed && !hidden(p) && !scripted(p) && playerPawn(s, slot);
        const bool held = (heldButtons(world, slot) & kButtonPrimary) != 0;
        if (p.action == Action::Heal) {
            if (!able || !held || !canHeal(world, slot, p.actionTarget)) cancelAction(world, slot);
            else ++p.actionTicks;
            continue;
        }
        if (p.action != Action::None || !able || !held) continue;
        const u32 target = healTarget(world, slot);
        if (target == kNoSlot) continue;
        p.action = Action::Heal;
        p.actionTarget = target;
        p.actionTicks = 0;
        ++s.heals;
        world.events.push(makeEvent(EventKind::HealStart, static_cast<u8>(slot), pawnAt(s, target), 0.0f, static_cast<u8>(target)));
    }
}

void updateHealth(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (!isSurvivor(p) || p.health == Health::Healthy) continue;
        bool healed = false;
        for (u32 other = 0; other < s.playerCount; ++other) {
            const PlayerSlot& o = s.slots[other];
            healed |= o.action == Action::Heal && o.actionTarget == slot;
        }
        const u32 rate = healed ? std::max(t.healMultiplier, 1u) : 1u;
        p.recover = p.recover > rate ? p.recover - rate : 0u;
        if (p.recover > 0) continue;
        const Health next = p.health == Health::Downed ? Health::Vulnerable : Health::Healthy;
        setHealth(world, slot, next);
        world.events.push(makeEvent(EventKind::Recovered, static_cast<u8>(slot), pawnAt(s, slot), static_cast<f32>(next)));
        if (next == Health::Healthy) // nothing left to heal: the healers stop
            for (u32 other = 0; other < s.playerCount; ++other)
                if (s.slots[other].action == Action::Heal && s.slots[other].actionTarget == slot) cancelAction(world, other);
    }
}

u32 healQuery(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const bool able = isSurvivor(p) && p.health != Health::Downed && !hidden(p) && !scripted(p) && playerPawn(world.state, slot);
    return able ? healTarget(world, slot) : kNoSlot;
}

} // namespace fusetag
