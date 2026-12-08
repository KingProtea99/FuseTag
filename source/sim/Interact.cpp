// Interaction prompts: the same selections the systems make, joined (sim/Interact.h).
#include "sim/Interact.h"

#include "sim/Systems.h"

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
    case 3: i.kind = InteractKind::Stir, i.blocked = InteractBlock::NeedHerbs; break; // const-ok: codes of cauldronQuery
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
        // Primary: heal, gather, stir or kick (the order the systems start them)
        if (const u32 t = healQuery(world, slot); t != kNoSlot) {
            out.primary = {InteractKind::Heal, InteractBlock::None, t, pawnAt(s, t)};
        } else if (const u32 g = gatherQuery(world, slot); g != kNoSlot) {
            out.primary = {InteractKind::Gather, InteractBlock::None, g, s.herbSpots[g].position};
        } else {
            out.primary = cauldronInteraction(world, slot);
        }
    }
    // Quick (Space): grab and a tagger's kick first, then windows, cabinets and barriers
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
    bool inside = false;
    if (const u32 c = cabinetQuery(world, slot, inside); c != kNoSlot) {
        out.quick = {inside ? InteractKind::Leave : isTagger(p) ? InteractKind::Open : InteractKind::Hide, InteractBlock::None, c, s.cabinets[c].center};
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
    case InteractKind::Gather: return "prompt.gather";
    case InteractKind::Stir: return "prompt.stir";
    case InteractKind::Heal: return "prompt.heal";
    case InteractKind::Kick: return "prompt.kick";
    case InteractKind::Grab: return "prompt.grab";
    case InteractKind::Vault: return "prompt.vault";
    case InteractKind::Hide: return "prompt.hide";
    case InteractKind::Leave: return "prompt.leave";
    case InteractKind::Open: return "prompt.open";
    case InteractKind::Raise: return "prompt.raise";
    case InteractKind::Pass: return "prompt.pass";
    case InteractKind::Break: return "prompt.break";
    case InteractKind::None: break;
    }
    return "";
}

const char* interactBlockStringKey(InteractBlock reason) {
    switch (reason) {
    case InteractBlock::NeedHerbs: return "prompt.block.herbs";
    case InteractBlock::Locked: return "prompt.block.locked";
    case InteractBlock::None: break;
    }
    return "";
}

} // namespace fusetag
