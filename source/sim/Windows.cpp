// Windows: a sill (static box from the VaultWindow object) that blocks everyone; crossing it is a vault. Holding interact within
// vaultReach of either face (and inside its width) starts one if nobody else is vaulting it; it then finishes on its own.
// The body leaves physics for the vault (ghost) and follows a script from where it stood to the other side with a small arc:
// vaultRun for a running survivor (loud), vaultWalk walking or crouching, vaultTagger for taggers. One user at a time.
// Barrier passes (sim/Barriers.cpp) use the same scripted move.
#include "sim/Systems.h"

#include "mealkit/core/DetMath.h"

#include <cmath>

namespace fusetag {
namespace {

Vec3 flatPerp(const Vec3& axis) { return {-axis.z, 0.0f, axis.x}; }

bool canVault(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const bool survivor = isSurvivor(p) && p.health != Health::Downed && !hidden(p);
    return (survivor || isTagger(p)) && playerPawn(world.state, slot) && !frozen(world.state, slot) && p.lunge == 0;
}

// The window this position can vault (nearest in reach and free), kNoSlot if none
u32 vaultTarget(const World& world, const Vec3& at) {
    const WorldState& s = world.state;
    const Tuning& t = world.tuning;
    u32 best = kNoSlot;
    f32 bestGap = 0.0f;
    for (u32 i = 0; i < s.windowCount; ++i) {
        const WindowSpot& w = s.windows[i];
        if (w.user != kNoSlot || !w.sealed.ready(s.tick)) continue; // one user; Sealing Sill
        const Vec3 d = at - w.center;
        const f32 along = std::fabs(d.x * w.axis.x + d.z * w.axis.z) - w.halfDepth;
        const Vec3 perp = flatPerp(w.axis);
        const f32 side = std::fabs(d.x * perp.x + d.z * perp.z);
        if (along < 0.0f || along > t.vaultReach + t.pawnRadius || side > w.halfWidth) continue;
        if (at.y < w.center.y - t.pawnHalfHeight * 2.0f || at.y > w.top + t.pawnHalfHeight * 2.0f) continue; // const-ok: two body heights
        if (best == kNoSlot || along < bestGap) best = i, bestGap = along;
    }
    return best;
}

void startVault(World& world, u32 slot, u32 window) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    PlayerSlot& p = s.slots[slot];
    WindowSpot& w = s.windows[window];
    const Pawn* pawn = playerPawn(s, slot);
    const Vec3 d = pawn->position - w.center;
    const Vec3 perp = flatPerp(w.axis);
    const f32 lateral = std::clamp(d.x * perp.x + d.z * perp.z, -std::max(w.halfWidth - t.pawnRadius, 0.0f),
                                   std::max(w.halfWidth - t.pawnRadius, 0.0f));
    const f32 out = w.halfDepth + t.pawnRadius + t.vaultReach * 0.25f; // const-ok: land a little past the sill
    p.moveFrom = pawn->position;
    p.moveTo = w.center + w.axis * (-windowSide(w, pawn->position) * out) + perp * lateral;
    p.moveTo.y = pawn->position.y;
    const bool loud = isSurvivor(p) && !p.walking && !p.crouching;
    p.moveTicks = std::max(isTagger(p) ? t.vaultTagger.value : loud ? t.vaultRun.value : t.vaultWalk.value, 1u);
    // Leap: a running vault is shorter and ends with a speed boost (exhaustion)
    if (const PerkKind* leap = perkOf(world, slot, PerkEffect::Leap); leap && loud && p.running && p.exhaust == 0) {
        p.moveTicks = std::max(static_cast<u32>(static_cast<f32>(p.moveTicks) * (1.0f - leap->amount2)), 1u);
        p.leapPending = true;
        exhaust(world, slot);
        perkUsed(world, slot, PerkEffect::Leap);
    }
    // Sealing Sill (a tagger's perk): a window a survivor vaults is sealed after the vault, once per cooldown
    if (isSurvivor(p) && w.sealCooldown.ready(s.tick)) {
        for (u32 tagger = 0; tagger < s.playerCount; ++tagger) {
            const PerkKind* sill = perkOf(world, tagger, PerkEffect::SealingSill);
            if (!sill) continue;
            w.sealed.start(s.tick, p.moveTicks + sill->time.value);
            w.sealCooldown.start(s.tick, sill->time2);
            perkUsed(world, tagger, PerkEffect::SealingSill);
            world.events.push(makeEvent(EventKind::WindowSealed, static_cast<u8>(tagger), w.center, 0.0f));
            break;
        }
    }
    p.action = Action::Vault;
    p.actionTarget = window;
    p.actionTicks = 0;
    w.user = slot;
    ++p.vaults;
    ++s.vaults;
    setGhost(world, slot, true);
    world.events.push(makeEvent(EventKind::Vault, static_cast<u8>(slot), w.center, loud ? 1.0f : 0.0f));
}

} // namespace

f32 windowSide(const WindowSpot& w, const Vec3& p) {
    const Vec3 d = p - w.center;
    return d.x * w.axis.x + d.z * w.axis.z >= 0.0f ? 1.0f : -1.0f;
}

void finishScriptedMove(World& world, u32 slot) {
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[slot];
    const bool vault = p.action == Action::Vault;
    if (Pawn* pawn = s.pawns.get(p.pawn)) {
        pawn->position = p.moveTo;
        pawn->velocity = {};
    }
    if (vault && p.actionTarget < s.windowCount && s.windows[p.actionTarget].user == slot) s.windows[p.actionTarget].user = kNoSlot;
    if (p.leapPending) { // Leap: the boost after landing
        p.leapPending = false;
        if (const PerkKind* leap = perkOf(world, slot, PerkEffect::Leap)) {
            p.perkBoost.start(s.tick, leap->time);
            p.perkBoostMul = leap->amount;
        }
    }
    p.action = Action::None;
    p.actionTarget = kNoSlot;
    p.actionTicks = 0;
    if (!(isSurvivor(p) && p.health == Health::Downed)) setGhost(world, slot, false); // the downed stay a ghost
    world.events.push(makeEvent(vault ? EventKind::VaultEnd : EventKind::BarrierPass, static_cast<u8>(slot), p.moveTo, 0.0f));
}

void updateWindows(World& world) {
    WorldState& s = world.state;
    if (!matchPlaying(world)) return;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        if (scripted(p)) { // vaults and barrier passes move along their script
            Pawn* pawn = s.pawns.get(p.pawn);
            if (!pawn) continue;
            const f32 k = std::min(1.0f, static_cast<f32>(++p.actionTicks) / static_cast<f32>(std::max(p.moveTicks, 1u)));
            const f32 lift = p.action == Action::Vault ? world.tuning.vaultHeight * mealkit::detSin(mealkit::kDetPi * k) : 0.0f;
            const Vec3 at = p.moveFrom + (p.moveTo - p.moveFrom) * k + Vec3{0.0f, lift, 0.0f};
            pawn->velocity = (at - pawn->position) / world.tickDt;
            pawn->position = at;
            if (k >= 1.0f) finishScriptedMove(world, slot);
            continue;
        }
        if (p.action != Action::None || (heldButtons(world, slot) & kButtonQuick) == 0 || !canVault(world, slot)) continue;
        const u32 window = vaultTarget(world, playerPawn(s, slot)->position);
        if (window != kNoSlot) startVault(world, slot, window);
    }
}

u32 vaultQuery(const World& world, u32 slot) {
    const Pawn* pawn = playerPawn(world.state, slot);
    return pawn && canVault(world, slot) ? vaultTarget(world, pawn->position) : kNoSlot;
}

} // namespace fusetag
