// Crows (rules v3, docs/RULES_V3.md 5): a survivor who does nothing meaningful for crowStage1/2/3 draws crows, stage by stage; at the
// last stage taggers see where they are (the view shows it through walls, bots chase them). Meaningful: stirring, opening a gate,
// vaulting, raising or passing a barrier, being chased or downed, or moving more than crowMoveDistance from the anchor point (the
// anchor then moves there). Any of these clears the crows. Taggers and statues have none.
#include "sim/Systems.h"

namespace fusetag {
namespace {

void setCrows(World& world, u32 slot, u32 stage) {
    PlayerSlot& p = world.state.slots[slot];
    if (p.crows == stage) return;
    p.crows = stage;
    world.events.push(makeEvent(EventKind::Crows, static_cast<u8>(slot), pawnAt(world.state, slot), static_cast<f32>(stage)));
}

} // namespace

void updateCrows(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const Pawn* pawn = playerPawn(s, slot);
        if (!isSurvivor(p) || !pawn) {
            p.idleTicks = 0;
            if (pawn) p.crowAnchor = pawn->position;
            setCrows(world, slot, 0);
            continue;
        }
        const bool working = p.action == Action::Stir || p.action == Action::Gate || p.action == Action::Vault ||
                             p.action == Action::Raise || p.action == Action::Pass;
        const bool moved = flatDistance2(pawn->position, p.crowAnchor) > t.crowMoveDistance * t.crowMoveDistance;
        if (working || moved || p.chasedBy != kNoSlot || p.health == Health::Downed) {
            p.idleTicks = 0;
            p.crowAnchor = pawn->position;
            setCrows(world, slot, 0);
            continue;
        }
        ++p.idleTicks;
        const u32 stage = p.idleTicks >= t.crowStage3.value ? 3u : p.idleTicks >= t.crowStage2.value ? 2u : p.idleTicks >= t.crowStage1.value ? 1u : 0u; // const-ok: stages
        setCrows(world, slot, stage);
    }
}

} // namespace fusetag
