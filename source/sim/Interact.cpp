// Interaction prompts: the same selections the systems make, joined (sim/Interact.h).
#include "sim/Interact.h"
#include "sim/Queries.h"

#include "sim/systems/Barriers.h"
#include "sim/systems/Cauldrons.h"
#include "sim/systems/Exits.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Match.h"
#include "sim/systems/Tag.h"
#include "sim/systems/Windows.h"

namespace fusetag {
namespace {

Interaction cauldronInteraction(const World& world, u32 slot) {
    Interaction i;
    u32 mode = 0;
    const u32 c = cauldronQuery(world, slot, mode);
    if (c == kNoSlot || mode == 0) return i;
    i.target = c;
    i.at = world.state.cauldrons[c].position;
    switch (mode) {
    case 1: i.kind = InteractKind::Stir; break;      // const-ok: codes of cauldronQuery
    case 2: i.kind = InteractKind::Kick; break;      // const-ok: codes of cauldronQuery
    default: i.kind = InteractKind::Stir, i.blocked = InteractBlock::Locked; break;
    }
    return i;
}

} // namespace

Interactions findInteractions(const World& world, u32 slot) {
    Interactions out;
    const WorldState& s = world.state;
    if (slot >= s.playerCount || !matchPlaying(world)) return out;
    const PlayerSlot& p = s.slots[slot];
    if (p.action != Action::None) return out; // already doing something: the progress bar says what
    if (isSurvivor(p)) {
        // Primary: stir, then open a gate (the order the systems start them)
        out.primary = cauldronInteraction(world, slot);
        if (out.primary.kind == InteractKind::None)
            if (const u32 g = gateQuery(world, slot); g != kNoSlot) out.primary = {InteractKind::Gate, InteractBlock::None, g, s.gates[g].center};
        if (hatchQuery(world, slot)) {
            out.quick = {InteractKind::Hatch, InteractBlock::None, s.hatch, s.hatchSpots[s.hatch]};
            return out;
        }
    }
    // Quick (Space): the hatch, grab and a tagger's kick first, then windows and barriers
    if (isTagger(p)) {
        if (const u32 t = grabQuery(world, slot); t != kNoSlot) {
            out.quick = {InteractKind::Grab, InteractBlock::None, t, pawnAt(s, t)};
            return out;
        }
        if (Interaction k = cauldronInteraction(world, slot); k.kind == InteractKind::Kick) {
            out.quick = k;
            return out;
        }
    }
    if (const u32 w = vaultQuery(world, slot); w != kNoSlot) {
        out.quick = {InteractKind::Vault, InteractBlock::None, w, s.windows[w].center};
        return out;
    }
    bool pass = false;
    if (const u32 b = barrierQuery(world, slot, pass); b != kNoSlot) {
        const InteractKind kind = isTagger(p) ? InteractKind::Break : pass ? InteractKind::Pass : InteractKind::Raise;
        out.quick = {kind, InteractBlock::None, b, s.barriers[b].center};
    }
    return out;
}

const char* interactStringKey(InteractKind kind) {
    switch (kind) {
    case InteractKind::Stir: return "prompt.stir";
    case InteractKind::Gate: return "prompt.gate";
    case InteractKind::Hatch: return "prompt.hatch";
    case InteractKind::Kick: return "prompt.kick";
    case InteractKind::Grab: return "prompt.grab";
    case InteractKind::Vault: return "prompt.vault";
    case InteractKind::Raise: return "prompt.raise";
    case InteractKind::Pass: return "prompt.pass";
    case InteractKind::Break: return "prompt.break";
    case InteractKind::None: break;
    }
    return "";
}

const char* interactBlockStringKey(InteractBlock reason) {
    switch (reason) {
    case InteractBlock::Locked: return "prompt.block.locked";
    case InteractBlock::None: break;
    }
    return "";
}

} // namespace fusetag
