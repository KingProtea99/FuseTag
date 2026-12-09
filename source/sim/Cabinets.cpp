// Cabinets: a survivor taps Space in front of an empty cabinet's door and the enter motion runs to its end on its own (like a vault):
// cabinetEnter walking (quiet), cabinetEnterFast running (a loud noise). Tapping Space again inside starts the leave motion the same way:
// cabinetExit, or cabinetExitFast with the run button held (loud). A hit cancels either motion. A cabinet just left is locked for cabinetLock
// (no popping in and out in front of a tagger). docs/IMPROVEMENTS_2026-12-09b.md 4.3.
// `quickLatch` keeps a Space that is still down from starting the next motion at once. Hidden survivors have no body (ghost inside the box) and can't be seen, hit,
// healed or grabbed. A tagger holds interact for cabinetOpen at the door: with a survivor inside, the two swap roles on the spot
// (whatever the survivor's state); empty, nothing happens. One user per cabinet at a time (entering, leaving or opening).
// Hidden is a rendering rule only: every peer holds the full state (docs/ENGINE_NOTES.md).
#include "sim/Systems.h"

namespace fusetag {
namespace {

Vec3 doorSpot(const World& world, const CabinetSpot& c) {
    const f32 out = c.halfDepth + world.tuning.pawnRadius + world.tuning.cabinetRange * 0.25f; // const-ok: a step from the door
    Vec3 at = c.center + c.front * out;
    at.y = c.floor + world.tuning.pawnHalfHeight;
    return at;
}

bool atDoor(const World& world, u32 slot, u32 cabinet) {
    const Pawn* pawn = playerPawn(world.state, slot);
    if (!pawn || cabinet >= world.state.cabinetCount) return false;
    const f32 r = world.tuning.cabinetRange;
    return flatDistance2(pawn->position, doorSpot(world, world.state.cabinets[cabinet])) <= r * r &&
           sameFloor(world, *pawn, world.state.cabinets[cabinet].floor);
}

// The nearest free cabinet whose door the slot stands at, kNoSlot if none
u32 doorTarget(const World& world, u32 slot) {
    const WorldState& s = world.state;
    const Pawn* pawn = playerPawn(s, slot);
    u32 best = kNoSlot;
    f32 bestD2 = world.tuning.cabinetRange * world.tuning.cabinetRange;
    for (u32 i = 0; i < s.cabinetCount; ++i) {
        if (s.cabinets[i].user != kNoSlot || !sameFloor(world, *pawn, s.cabinets[i].floor)) continue;
        if (isSurvivor(s.slots[slot]) && !s.cabinets[i].lock.ready(s.tick)) continue; // just left
        const f32 d2 = flatDistance2(pawn->position, doorSpot(world, s.cabinets[i]));
        if (d2 <= bestD2 && (best == kNoSlot || d2 < bestD2)) best = i, bestD2 = d2;
    }
    return best;
}

// Quick Hands: the tagger opens faster
u32 openTicks(const World& world, u32 tagger) {
    const u32 base = world.tuning.cabinetOpen.value;
    const PerkKind* quick = perkOf(world, tagger, PerkEffect::QuickHands);
    return quick ? std::max(static_cast<u32>(static_cast<f32>(base) * (1.0f - quick->amount)), 1u) : base;
}

void startAction(World& world, u32 slot, Action action, u32 cabinet) {
    PlayerSlot& p = world.state.slots[slot];
    p.action = action;
    p.actionTarget = cabinet;
    p.actionTicks = 0;
    world.state.cabinets[cabinet].user = slot;
}

void endAction(World& world, u32 slot) {
    PlayerSlot& p = world.state.slots[slot];
    if (p.actionTarget < world.state.cabinetCount) world.state.cabinets[p.actionTarget].user = kNoSlot;
    p.action = Action::None;
    p.actionTarget = kNoSlot;
    p.actionTicks = 0;
}

void hide(World& world, u32 slot, u32 cabinet) {
    WorldState& s = world.state;
    CabinetSpot& c = s.cabinets[cabinet];
    PlayerSlot& p = s.slots[slot];
    c.occupant = slot;
    p.cabinet = cabinet;
    setGhost(world, slot, true);
    if (Pawn* pawn = s.pawns.get(p.pawn)) pawn->position = {c.center.x, c.floor + world.tuning.pawnHalfHeight, c.center.z};
    world.events.push(makeEvent(EventKind::CabinetHide, static_cast<u8>(slot), c.center, 0.0f));
}

void open(World& world, u32 tagger, u32 cabinet) {
    WorldState& s = world.state;
    CabinetSpot& c = s.cabinets[cabinet];
    c.openedAt = s.tick + 1;
    if (hasPerk(world, tagger, PerkEffect::QuickHands)) perkUsed(world, tagger, PerkEffect::QuickHands);
    const u32 inside = c.occupant;
    world.events.push(makeEvent(EventKind::CabinetOpen, static_cast<u8>(tagger), c.center, inside != kNoSlot ? 1.0f : 0.0f,
                                inside != kNoSlot ? static_cast<u8>(inside) : kNoPlayer));
    if (inside == kNoSlot) return;
    if (s.slots[inside].action == Action::Leave) endAction(world, inside);
    leaveCabinet(world, inside);
    ++s.catches;
    swapRoles(world, tagger, inside); // caught: the survivor becomes a tagger, whatever their state
}

} // namespace

void leaveCabinet(World& world, u32 slot) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    if (p.cabinet >= s.cabinetCount) return;
    CabinetSpot& c = s.cabinets[p.cabinet];
    c.occupant = kNoSlot;
    c.lock.start(s.tick, world.tuning.cabinetLock);
    p.cabinet = kNoSlot;
    if (Pawn* pawn = s.pawns.get(p.pawn)) pawn->position = doorSpot(world, c);
    setGhost(world, slot, false); // the body the state asks for (a ragdoll when downed)
    world.events.push(makeEvent(EventKind::CabinetLeave, static_cast<u8>(slot), c.center, 0.0f));
}

void updateCabinets(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        const bool held = (heldButtons(world, slot) & kButtonQuick) != 0;
        const bool survivor = isSurvivor(p) && p.health != Health::Downed && playerPawn(s, slot);
        const bool tagger = isTagger(p) && playerPawn(s, slot) && !frozen(s, slot) && p.lunge == 0;
        switch (p.action) {
        case Action::Enter:
            if (!survivor || hidden(p) || !atDoor(world, slot, p.actionTarget) || s.cabinets[p.actionTarget].occupant != kNoSlot) {
                cancelAction(world, slot);
            } else if (++p.actionTicks >= std::max(p.moveTicks, 1u)) {
                const u32 c = p.actionTarget;
                endAction(world, slot);
                hide(world, slot, c);
                p.quickLatch = held;
            }
            continue;
        case Action::Leave:
            if (!hidden(p)) cancelAction(world, slot);
            else if (++p.actionTicks >= std::max(p.moveTicks, 1u)) {
                endAction(world, slot);
                leaveCabinet(world, slot);
                p.quickLatch = held;
            }
            continue;
        case Action::Open:
            if (!held || !tagger || !atDoor(world, slot, p.actionTarget)) cancelAction(world, slot);
            else if (++p.actionTicks >= openTicks(world, slot)) {
                const u32 c = p.actionTarget;
                endAction(world, slot);
                open(world, slot, c);
            }
            continue;
        default: break;
        }
        if (!held) p.quickLatch = false;
        if (p.action != Action::None || !held || p.quickLatch) continue;
        if (hidden(p)) { // inside: tapping Space again goes back out
            if (survivor && s.cabinets[p.cabinet].user == kNoSlot) {
                const bool fast = (heldButtons(world, slot) & kButtonRun) != 0;
                const u32 c = p.cabinet;
                startAction(world, slot, Action::Leave, c);
                p.moveTicks = fast ? t.cabinetExitFast.value : t.cabinetExit.value;
                if (fast) loudNoise(world, slot, s.cabinets[c].center);
            }
            continue;
        }
        if (!survivor && !tagger) continue;
        const u32 c = doorTarget(world, slot);
        if (c == kNoSlot) continue;
        if (tagger) {
            startAction(world, slot, Action::Open, c);
            world.events.push(makeEvent(EventKind::CabinetOpenStart, static_cast<u8>(slot), s.cabinets[c].center, 0.0f));
        } else if (s.cabinets[c].occupant == kNoSlot) {
            const bool fast = p.running;
            startAction(world, slot, Action::Enter, c);
            p.moveTicks = fast ? t.cabinetEnterFast.value : t.cabinetEnter.value;
            if (fast) loudNoise(world, slot, s.cabinets[c].center);
            world.events.push(makeEvent(EventKind::CabinetEnter, static_cast<u8>(slot), s.cabinets[c].center, 0.0f));
        }
    }
}

u32 cabinetQuery(const World& world, u32 slot, bool& inside) {
    const WorldState& s = world.state;
    const PlayerSlot& p = s.slots[slot];
    inside = false;
    const bool survivor = isSurvivor(p) && p.health != Health::Downed && playerPawn(s, slot);
    const bool tagger = isTagger(p) && playerPawn(s, slot) && !frozen(s, slot) && p.lunge == 0;
    if (hidden(p)) {
        inside = true;
        return survivor && s.cabinets[p.cabinet].user == kNoSlot ? p.cabinet : kNoSlot;
    }
    if (!survivor && !tagger) return kNoSlot;
    const u32 c = doorTarget(world, slot);
    if (c == kNoSlot || (!tagger && s.cabinets[c].occupant != kNoSlot)) return kNoSlot; // a survivor can't enter an occupied one
    return c;
}

} // namespace fusetag
