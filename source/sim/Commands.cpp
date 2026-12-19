// Confirmed command processing: at the very start of World::step(), this tick's commands in player index → send order.
// Game commands are MEALKIT_STRUCTs the view side sends with mealkit::sim::sendCommand(session, value) and reads here with c.read(value).
#include "sim/Commands.h"
#include "sim/Queries.h"
#include "sim/systems/ApplyCommands.h"
#include "sim/systems/Attack.h"
#include "sim/systems/Escape.h"
#include "sim/systems/Exits.h"
#include "sim/systems/Health.h"
#include "sim/systems/Match.h"
#include "sim/systems/Players.h"
#include "sim/systems/Tag.h"

#include "mealkit/sim/Commands.h"
#include "sim/tuning/CauldronTuning.h"

namespace fusetag {
namespace {

void applyCheat(World& world, const DebugCheat& d) {
    WorldState& s = world.state;
    if (d.slot >= s.playerCount) return;
    PlayerSlot& p = s.slots[d.slot];
    const bool playing = matchPlaying(world);
    switch (d.kind) {
    case CheatKind::MakeTagger: // swaps roles with the first other tagger (or just becomes one if there is none)
        if (!playing || !isSurvivor(p)) return;
        for (u32 other = 0; other < s.playerCount; ++other)
            if (isTagger(s.slots[other])) {
                if (p.health != Health::Downed) setHealth(world, d.slot, Health::Downed);
                swapRoles(world, other, d.slot);
                return;
            }
        p.role = Role::Tagger;
        break;
    case CheatKind::Hit:
        if (playing) hitSurvivor(world, kNoSlot, d.slot);
        break;
    case CheatKind::Down:
        if (playing && isSurvivor(p)) setHealth(world, d.slot, Health::Downed);
        break;
    case CheatKind::Recover:
        if (playing && isSurvivor(p)) setHealth(world, d.slot, Health::Healthy);
        break;
    case CheatKind::ToggleNavDebug: world.navDebug = !world.navDebug; break;
    case CheatKind::PowerGates: // every cauldron done
        if (!playing) return;
        for (u32 i = 0; i < s.cauldronCount; ++i)
            if (!s.cauldrons[i].done) s.cauldrons[i].done = true, s.cauldrons[i].progress = tuningOf<CauldronTuning>(world).brewTime.value, ++s.cauldronsDone;
        powerGates(world);
        break;
    case CheatKind::Escape:
        if (playing && isSurvivor(p)) escape(world, d.slot);
        break;
    }
}

} // namespace

void applyCommands(World& world, const mealkit::session::TickInputs& inputs) {
    mealkit::sim::forEachCommand(inputs, [&](const mealkit::sim::Command& c) {
        if (mealkit::sim::Presence p; mealkit::sim::readPresence(c, p)) {
            setPresence(world, p);
            return;
        }
        if (DebugCheat d; c.read(d)) applyCheat(world, d);
        if (StatueChoice sc; c.read(sc) && matchPlaying(world)) chooseStatue(world, c.player, sc.choice);
    });
}

} // namespace fusetag
