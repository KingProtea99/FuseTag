#pragma once

#include "sim/World.h"

// What the interaction buttons would start for a player right now (docs/DBD_OVERHAUL.md 5). One query for the prompts ("[LMB] Gather",
// "[Space] Vault"): each result comes from the same selection function the system itself uses when the button is held (sim/Systems.h
// "Interaction queries"), in the order World::step() starts them, so a prompt is never shown for something that wouldn't happen.
// Read-only: the view calls it every frame, and nothing in the simulation depends on it.
namespace fusetag {

enum class InteractKind : mealkit::u8 {
    None,
    Gather,   // primary (survivor)
    Stir,
    Heal,
    Kick,     // a cauldron: primary for a survivor, quick for a tagger
    Grab,     // quick (tagger)
    Vault,    // quick
    Hide,
    Leave,
    Open,     // a tagger opens a cabinet
    Raise,
    Pass,
    Break
};
enum class InteractBlock : mealkit::u8 { None, NeedHerbs, Locked };

struct Interaction {
    InteractKind kind = InteractKind::None;
    InteractBlock blocked = InteractBlock::None; // set: shown grayed with the reason, pressing does nothing
    u32 target = kNoSlot;                        // index of the herb source, cauldron, window, cabinet, barrier or the slot of a survivor
    Vec3 at;                                     // where the target is (for the highlight)
};

// The two prompts a player can have: the one for the primary button (left click) and the one for Space
struct Interactions {
    Interaction primary, quick;
};

Interactions findInteractions(const World& world, u32 slot);
const char* interactStringKey(InteractKind kind);          // "prompt.gather" ...
const char* interactBlockStringKey(InteractBlock reason);  // "prompt.block.herbs" ...

} // namespace fusetag
