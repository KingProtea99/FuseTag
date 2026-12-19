// Survivor states: healthy → (hit) vulnerable → (hit) downed. Each state recovers on its own timer: downed → vulnerable after
// downedToVulnerable, vulnerable → healthy after vulnerableToHealthy; a hit sets the new state's full timer (the "reset").
// Nobody heals anyone (rules v3); Second Wind makes one's own timer run faster.
// A downed survivor crawls as a limp ragdoll (sim/Players.cpp) and can't interact.
#include "sim/systems/Cauldrons.h"
#include "sim/Queries.h"
#include "sim/systems/Exits.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Info.h"
#include "sim/systems/Match.h"
#include "sim/systems/Perks.h"
#include "sim/systems/Players.h"
#include "sim/systems/Windows.h"
#include "sim/tuning/HealthTuning.h"

#include <algorithm>

namespace fusetag {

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
    case Action::Stir:
        kind = EventKind::StirStop;
        stopStirring(world, slot);
        break;
    case Action::Kick: kind = EventKind::KickStop; break;
    case Action::Gate:
        kind = EventKind::GateOpenStop;
        stopOpening(world, slot);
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
    const HealthTuning& tHealth = tuningOf<HealthTuning>(world);
    PlayerSlot& p = s.slots[slot];
    p.health = health;
    p.recover = health == Health::Downed ? tHealth.downedToVulnerable.value : health == Health::Vulnerable ? tHealth.vulnerableToHealthy.value : 0u;
    if (health == Health::Downed && !p.unbreakableUsed) // Unbreakable: the first time down a round, up sooner
        if (const PerkKind* tough = perkOf(world, slot, PerkEffect::Unbreakable)) {
            p.recover = static_cast<u32>(static_cast<f32>(p.recover) * tough->amount);
            p.unbreakableUsed = true;
            perkUsed(world, slot, PerkEffect::Unbreakable);
        }
    if (health == Health::Downed) cancelAction(world, slot); // can't interact while downed
    refreshBody(world, slot); // downed: a limp ragdoll; back up: a capsule
}

void updateHealth(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (!isSurvivor(p) || p.health == Health::Healthy) continue;
        // Second Wind: amount times as fast (whole steps plus a share of ticks for the fraction); Last Breath: an extra step
        u32 rate = 1u;
        if (const PerkKind* wind = perkOf(world, slot, PerkEffect::SecondWind)) {
            const f32 extra = std::max(wind->amount - 1.0f, 0.0f);
            const u32 whole = static_cast<u32>(extra);
            const u32 parts = static_cast<u32>((extra - static_cast<f32>(whole)) * 100.0f); // const-ok: percent of ticks
            rate += whole + ((s.tick * 37u) % 100u < parts ? 1u : 0u);                       // const-ok: spread the fraction over ticks
        }
        if (hasteTick(world, slot)) ++rate;
        p.recover = p.recover > rate ? p.recover - rate : 0u;
        if (p.recover > 0) continue;
        const Health next = p.health == Health::Downed ? Health::Vulnerable : Health::Healthy;
        setHealth(world, slot, next);
        world.events.push(makeEvent(EventKind::Recovered, static_cast<u8>(slot), pawnAt(s, slot), static_cast<f32>(next)));
    }
}

} // namespace fusetag
