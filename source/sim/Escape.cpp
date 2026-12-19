// Escape: walking out of an open gate or into the hatch (sim/Exits.cpp) makes a survivor escaped (a confirmed win, escape order kept
// for the results). They turn into a statue: three random looks from tables/statues.table are offered and they pick one within
// statueChoiceTime (a confirmed command, StatueChoice), the first one on timeout; meanwhile they stay where they got out. A statue can't be attacked or interact, moves at
// statueSpeed and is light (statueMass), so it can block others but gets pushed. It stays until the match ends.
#include "sim/systems/Escape.h"
#include "sim/systems/Health.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Match.h"
#include "sim/systems/Players.h"
#include "sim/tuning/EscapeTuning.h"

namespace fusetag {

void escape(World& world, u32 slot) {
    WorldState& s = world.state;
    const EscapeTuning& tEscape = tuningOf<EscapeTuning>(world);
    PlayerSlot& p = s.slots[slot];
    cancelAction(world, slot); // frees what they were using
    p.role = Role::Escaped;
    p.health = Health::Healthy;
    p.recover = 0;
    p.escapeOrder = ++s.escapedCount;
    p.escapeTick = s.tick;
    p.hitBoost = {};
    p.boost = {};
    // Three different looks at random (fewer rows: what there is)
    const u32 rows = world.tables.statues.size();
    u32 pool[kStatueChoices];
    u32 offered = 0;
    while (offered < kStatueChoices && offered < rows) {
        const u32 pick = s.rng.below(rows);
        bool taken = false;
        for (u32 k = 0; k < offered; ++k) taken |= pool[k] == pick;
        if (!taken) pool[offered++] = pick;
    }
    for (u32 k = 0; k < kStatueChoices; ++k) p.statueChoices[k] = k < offered ? pool[k] : kNoSlot;
    p.statueLook = kNoSlot;
    p.statueDeadline.start(s.tick, tEscape.statueChoiceTime);
    p.hold.start(s.tick, tEscape.statueChoiceTime); // stays there while choosing
    setStatueBody(world, slot);
    world.events.push(makeEvent(EventKind::Escaped, static_cast<u8>(slot), pawnAt(s, slot), static_cast<f32>(p.escapeOrder)));
}

void chooseStatue(World& world, u32 slot, u32 choice) {
    WorldState& s = world.state;
    if (slot >= s.playerCount || choice >= kStatueChoices) return;
    PlayerSlot& p = s.slots[slot];
    if (p.role != Role::Escaped || p.statueLook != kNoSlot) return;
    const u32 look = p.statueChoices[choice] != kNoSlot ? p.statueChoices[choice] : p.statueChoices[0];
    p.statueLook = look != kNoSlot ? look : 0u;
    p.hold = {};
    world.events.push(makeEvent(EventKind::StatueChosen, static_cast<u8>(slot), pawnAt(s, slot), static_cast<f32>(p.statueLook)));
}

void updateStatues(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        const PlayerSlot& p = s.slots[slot];
        if (p.role == Role::Escaped && p.statueLook == kNoSlot && p.statueDeadline.ready(s.tick)) chooseStatue(world, slot, 0);
    }
}

} // namespace fusetag
