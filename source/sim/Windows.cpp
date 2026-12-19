// Windows: a sill (static box from the VaultWindow object) that blocks everyone; crossing it is a vault. Holding interact within
// vaultReach of either face (and inside its width) starts one if nobody else is vaulting it; it then finishes on its own.
// The body leaves physics for the vault (ghost) and follows a script from where it stood to the other side with a small arc:
// three speeds for survivors like DbD (docs/IMPROVEMENTS_2026-12-09b.md 4.4): vaultFast running, lined up and after a run-up (a loud noise),
// vaultRun running otherwise, vaultWalk walking, crouching or standing; vaultTagger for taggers. One user at a time.
// A survivor who vaults the same window windowBlockCount times in a row while chased (each within windowStreakTime) blocks it for survivors
// for windowBlockTime (DbD's entity block); taggers cross blocked and sealed windows.
// Barrier passes (sim/Barriers.cpp) use the same scripted move.
#include "sim/systems/Info.h"
#include "sim/Queries.h"
#include "sim/systems/Match.h"
#include "sim/systems/Perks.h"
#include "sim/systems/Players.h"
#include "sim/systems/Windows.h"

#include "mealkit/core/DetMath.h"
#include "sim/tuning/PawnTuning.h"
#include "sim/tuning/WindowTuning.h"

#include <cmath>

namespace fusetag {
namespace {

Vec3 flatPerp(const Vec3& axis) { return {-axis.z, 0.0f, axis.x}; }

bool canVault(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const bool survivor = isSurvivor(p) && p.health != Health::Downed;
    return (survivor || isTagger(p)) && playerPawn(world.state, slot) && !frozen(world.state, slot) && p.lunge == 0;
}

// The window this position can vault (nearest in reach and free), kNoSlot if none
u32 vaultTarget(const World& world, const Vec3& at, bool ignoreSeal) {
    const WorldState& s = world.state;
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    const WindowTuning& tWindow = tuningOf<WindowTuning>(world);
    u32 best = kNoSlot;
    f32 bestGap = 0.0f;
    for (u32 i = 0; i < s.windowCount; ++i) {
        const WindowSpot& w = s.windows[i];
        if (w.user != kNoSlot || (!ignoreSeal && (!w.sealed.ready(s.tick) || !w.blocked.ready(s.tick)))) continue; // one user; taggers cross sealed and blocked ones
        const Vec3 d = at - w.center;
        const f32 along = std::fabs(d.x * w.axis.x + d.z * w.axis.z) - w.halfDepth;
        const Vec3 perp = flatPerp(w.axis);
        const f32 side = std::fabs(d.x * perp.x + d.z * perp.z);
        if (along < 0.0f || along > tWindow.vaultReach + tPawn.pawnRadius || side > w.halfWidth) continue;
        if (at.y < w.center.y - tPawn.pawnHalfHeight * 2.0f || at.y > w.top + tPawn.pawnHalfHeight * 2.0f) continue; // const-ok: two body heights
        if (best == kNoSlot || along < bestGap) best = i, bestGap = along;
    }
    return best;
}

void startVault(World& world, u32 slot, u32 window) {
    WorldState& s = world.state;
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    const WindowTuning& tWindow = tuningOf<WindowTuning>(world);
    PlayerSlot& p = s.slots[slot];
    WindowSpot& w = s.windows[window];
    const Pawn* pawn = playerPawn(s, slot);
    const Vec3 d = pawn->position - w.center;
    const Vec3 perp = flatPerp(w.axis);
    const f32 lateral = std::clamp(d.x * perp.x + d.z * perp.z, -std::max(w.halfWidth - tPawn.pawnRadius, 0.0f),
                                   std::max(w.halfWidth - tPawn.pawnRadius, 0.0f));
    const f32 out = w.halfDepth + tPawn.pawnRadius + tWindow.vaultReach * 0.25f; // const-ok: land a little past the sill
    p.moveFrom = pawn->position;
    p.moveTo = w.center + w.axis * (-windowSide(w, pawn->position) * out) + perp * lateral;
    p.moveTo.y = pawn->position.y;
    const bool loud = isSurvivor(p) && !p.walking && !p.crouching; // running: a medium or fast vault
    // Fast: facing the window within vaultFastAngle and running for vaultFastRunup before it
    const Vec3 toward = w.axis * -windowSide(w, pawn->position);
    const f32 facing = p.aim.x * toward.x + p.aim.z * toward.z;
    const bool fast = loud && p.running && p.runTicks >= tWindow.vaultFastRunup.value &&
                      facing >= mealkit::detCos(tWindow.vaultFastAngle * (mealkit::kDetPi / 180.0f)); // const-ok: degrees to radians
    p.moveTicks = std::max(isTagger(p) ? tWindow.vaultTagger.value : fast ? tWindow.vaultFast.value : loud ? tWindow.vaultRun.value : tWindow.vaultWalk.value, 1u);
    if (fast) loudNoise(world, slot, w.center);
    // Entity block: the same survivor vaulting this window again and again while chased (a tagger has them in sight, sim/Perks.cpp);
    // a vault out of a chase starts the count again
    if (isSurvivor(p) && tWindow.windowBlockCount > 0) {
        if (p.chasedBy == kNoSlot) w.streakSlot = kNoSlot, w.streak = 0;
        else if (w.streakSlot == slot && !w.streakTime.ready(s.tick)) ++w.streak;
        else w.streakSlot = slot, w.streak = 1;
        w.streakTime.start(s.tick, tWindow.windowStreakTime);
        if (w.streak >= tWindow.windowBlockCount) {
            w.blocked.start(s.tick, p.moveTicks + tWindow.windowBlockTime.value);
            w.streak = 0;
            w.streakSlot = kNoSlot;
            world.events.push(makeEvent(EventKind::WindowBlocked, static_cast<u8>(slot), w.center, 0.0f));
        }
    }
    // Leap: a running vault ends with a speed boost (exhaustion); amount2 is vault time saved (0 = the vault itself takes as long as ever)
    if (const PerkKind* leap = perkOf(world, slot, PerkEffect::Leap); leap && fast && p.exhaust == 0) { // after a fast vault (DbD's Lithe)
        p.moveTicks = std::max(static_cast<u32>(static_cast<f32>(p.moveTicks) * (1.0f - leap->amount2)), 1u);
        p.leapPending = true;
        exhaust(world, slot);
        perkUsed(world, slot, PerkEffect::Leap);
    }
    // Sealing Sill (a tagger's perk): when the tagger who has it vaults a window, that window is sealed for survivors after the vault,
    // once per cooldown per window. Taggers themselves always cross sealed windows.
    if (isTagger(p) && w.sealCooldown.ready(s.tick)) {
        if (const PerkKind* sill = perkOf(world, slot, PerkEffect::SealingSill)) {
            w.sealed.start(s.tick, p.moveTicks + sill->time.value);
            w.sealCooldown.start(s.tick, sill->time2);
            perkUsed(world, slot, PerkEffect::SealingSill);
            world.events.push(makeEvent(EventKind::WindowSealed, static_cast<u8>(slot), w.center, 0.0f));
        }
    }
    p.action = Action::Vault;
    p.actionTarget = window;
    p.actionTicks = 0;
    w.user = slot;
    ++p.vaults;
    ++s.vaults;
    setGhost(world, slot, true);
    world.events.push(makeEvent(EventKind::Vault, static_cast<u8>(slot), w.center, fast ? 2.0f : loud ? 1.0f : 0.0f));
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
    setGhost(world, slot, false); // the body the state asks for (a ragdoll when downed)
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
            const f32 lift = p.action == Action::Vault ? tuningOf<WindowTuning>(world).vaultHeight * mealkit::detSin(mealkit::kDetPi * k) : 0.0f;
            const Vec3 at = p.moveFrom + (p.moveTo - p.moveFrom) * k + Vec3{0.0f, lift, 0.0f};
            pawn->velocity = (at - pawn->position) / world.tickDt;
            pawn->position = at;
            if (k >= 1.0f) finishScriptedMove(world, slot);
            continue;
        }
        if (p.action != Action::None || (heldButtons(world, slot) & kButtonQuick) == 0 || !canVault(world, slot)) continue;
        const u32 window = vaultTarget(world, playerPawn(s, slot)->position, isTagger(p));
        if (window != kNoSlot) startVault(world, slot, window);
    }
}

u32 vaultQuery(const World& world, u32 slot) {
    const Pawn* pawn = playerPawn(world.state, slot);
    return pawn && canVault(world, slot) ? vaultTarget(world, pawn->position, isTagger(world.state.slots[slot])) : kNoSlot;
}

} // namespace fusetag
