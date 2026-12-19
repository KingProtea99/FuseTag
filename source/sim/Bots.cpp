// Bots v3 (rules v3, docs/RULES_V3.md). Taggers only chase survivors they can see (botSight, not behind walls) or that crows give away
// (stage 3); with nobody in sight they go to a cauldron being stirred within botHearRadius, one that blew up in a failed check within
// botHearTime (heard map-wide) or one Boil Over reveals, else follow the freshest footprint they can see within botTrackRadius, else
// wander. Near a cauldron with progress (botKickRadius) and nobody to chase they kick it.
// Survivors flee a tagger within botFleeRadius, or one they can see coming their way inside the terror radius. Statues stand in front of the nearest
// tagger within botStatueRadius (botStatueAhead along where it looks) to block it.
// Bot brain on the nav grid (also drives players whose input has kButtonAuto: --bot and headless tests).
// Every botThink ticks a bot picks a task (with some jitter, which is also its reaction time), then follows a nav path to it:
//   tagger:   Grab the nearest downed survivor (hold interact) when it's at least as close as anyone standing, else Chase the
//             nearest survivor it may hit: straight at them when close, attack (held: lunge) when in reach and in front.
//   survivor: Flee a tagger inside botFleeRadius; else Exit through an open gate; else open a powered gate (Gate); else the open
//             Hatch; else Stir at the nearest free cauldron that isn't done (hitting the reverse check botReaction after the flip,
//             missing botSkillMiss %); else Wander
//   map objects: a tagger whose prey is across a window or a raised barrier nearby Vaults it or Breaks it; a fleeing survivor near a
//             barrier with the tagger across it Raises it (a raised one on the tagger's side it Passes), near a window with the tagger
//             on its side Vaults it. Any survivor whose way to its goal crosses a raised barrier nearby Passes it. A started raise or
//             break hold is kept to the end, and crossing a window or barrier makes the bot decide again at once
//   abilities: a chasing tagger uses its set's ability by one rule each (abilityButton); a vulnerable runner with Dead Hard presses it
//             when a tagger comes within reach
//   downed:   Flee (crawl) from the nearest tagger. Escaped (statues): block taggers
// Paths are searched in slot order, at most botPathsPerTick per tick.
// The bot's buttons are state (PlayerSlot::botButtons), read by the systems through heldButtons().
#include "sim/systems/Barriers.h"
#include "sim/Queries.h"
#include "sim/systems/Bots.h"
#include "sim/systems/Exits.h"
#include "sim/systems/Helpers.h"
#include "sim/systems/Windows.h"

#include "mealkit/core/DetMath.h"
#include "mealkit/debug/DebugDraw.h"
#include "sim/tuning/AttackTuning.h"
#include "sim/tuning/BarrierTuning.h"
#include "sim/tuning/BotTuning.h"
#include "sim/tuning/CauldronTuning.h"
#include "sim/tuning/InfoTuning.h"
#include "sim/tuning/PawnTuning.h"
#include "sim/tuning/SwapTuning.h"
#include "sim/tuning/WindowTuning.h"

#include <algorithm>
#include <array>
#include <vector>
#include <cmath>

namespace fusetag {
namespace {

// What a bot presses for "interact" (it acts on whatever it stands at): survivors the primary button (stir, gate) and Space
// (vault, barrier, hatch); taggers Space (grab, kick, break). Their attack is the primary button, set by the Chase task only.
u8 interactButtons(const PlayerSlot& p) { return p.role == Role::Tagger ? kButtonFastHeld : static_cast<u8>(kButtonPrimary | kButtonFastHeld); }

Vec3 feetOf(const Pawn& p) { return {p.position.x, p.position.y - p.mover.halfHeight, p.position.z}; }

Vec3 clampToArena(const World& world, Vec3 p) {
    return {std::clamp(p.x, world.arenaMin.x, world.arenaMax.x), p.y, std::clamp(p.z, world.arenaMin.z, world.arenaMax.z)};
}

// The nearest slot matching `want` (slot order on ties), with its squared distance
template <class Want>
u32 nearest(const World& world, u32 self, const Pawn& pawn, f32& bestD2, Want want) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        if (slot == self || !want(s.slots[slot], slot)) continue;
        const Pawn* other = playerPawn(s, slot);
        if (!other) continue;
        const f32 d2 = flatDistance2(other->position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = slot, bestD2 = d2;
    }
    return best;
}

u32 nearestTagger(const World& world, u32 self, const Pawn& pawn, f32& d2) {
    return nearest(world, self, pawn, d2, [](const PlayerSlot& p, u32) { return isTagger(p); });
}

// Of botFleeSamples random spots botFleeDistance away (on the nav grid, inside the arena), the one farthest from the hunter
Vec3 fleeSpot(World& world, const Pawn& pawn, const Vec3& hunter) {
    const BotTuning& tBot = tuningOf<BotTuning>(world);
    mealkit::Pcg32& rng = world.state.rng;
    const Vec3 feet = feetOf(pawn);
    Vec3 best = feet;
    f32 bestD2 = -1.0f;
    for (u32 i = 0; i < tBot.botFleeSamples; ++i) {
        const f32 angle = rng.range(-mealkit::kDetPi, mealkit::kDetPi);
        const Vec3 at = clampToArena(world, feet + Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * tBot.botFleeDistance);
        const u32 node = world.nav.empty() ? mealkit::sim::NavGrid::kNone : world.nav.nearest(at);
        const Vec3 spot = node == mealkit::sim::NavGrid::kNone ? at : world.nav.position(node);
        const f32 d2 = flatDistance2(spot, hunter);
        if (d2 > bestD2) bestD2 = d2, best = spot;
    }
    return best;
}

Vec3 wanderSpot(World& world, const Pawn& pawn) {
    mealkit::Pcg32& rng = world.state.rng;
    const f32 angle = rng.range(-mealkit::kDetPi, mealkit::kDetPi);
    const f32 dist = rng.range(0.5f, 1.0f) * tuningOf<BotTuning>(world).botWanderRadius; // const-ok: at least half the radius
    return clampToArena(world, feetOf(pawn) + Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * dist);
}

// The nearest free cauldron that isn't done. The one the bot already heads for counts as botKeepTarget times its distance, so two
// cauldrons at about the same distance don't swap every think
u32 nearestFreeCauldron(const World& world, u32 self, const Pawn& pawn, u32 keep) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        const CauldronSpot& c = s.cauldrons[i];
        if (c.done || (c.user != kNoSlot && c.user != self) || !c.lockout.ready(s.tick)) continue;
        f32 d2 = flatDistance2(c.position, pawn.position);
        if (i == keep) d2 *= tuningOf<BotTuning>(world).botKeepTarget * tuningOf<BotTuning>(world).botKeepTarget;
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

// The nearest cauldron a tagger may kick within botKickRadius (progress, not done, not locked), kNoSlot if none
u32 nearestKickable(const World& world, const Pawn& pawn, f32& bestD2) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    bestD2 = tuningOf<BotTuning>(world).botKickRadius * tuningOf<BotTuning>(world).botKickRadius;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        const CauldronSpot& c = s.cauldrons[i];
        if (c.progress == 0 || c.done || !c.lockout.ready(s.tick)) continue;
        const f32 d2 = flatDistance2(c.position, pawn.position);
        if (d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

// The nearest gate that is open (or closed and free to open), kNoSlot if none
u32 nearestGate(const World& world, const Pawn& pawn, bool open) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.gateCount; ++i) {
        const GateSpot& g = s.gates[i];
        if (g.open != open || (!open && g.user != kNoSlot)) continue;
        const f32 d2 = flatDistance2(g.center, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

bool clearLine(const World& world, const Pawn& pawn, const Vec3& to);

// Within botSight and not behind a wall
bool canSee(const World& world, const Pawn& pawn, const Pawn& other) {
    const f32 r = tuningOf<BotTuning>(world).botSight;
    return flatDistance2(pawn.position, other.position) <= r * r && clearLine(world, pawn, other.position);
}

// Nothing but characters between the pawn and a point (else head straight for it would walk into a wall)
bool clearLine(const World& world, const Pawn& pawn, const Vec3& to) {
    mealkit::physics::RayHit hit;
    const Vec3 d{to.x - pawn.position.x, 0.0f, to.z - pawn.position.z};
    if (!world.physics.castRay(pawn.position, d, hit, pawn.mover.body)) return true;
    for (auto [id, other] : world.state.pawns)
        if (pawnOwnsBody(other, hit.body)) return true;
    return false;
}

// A goal at a map object, on that object's floor (y = its floor height): the nav grid then finds the right layer on
// multi-floor maps (a cauldron on a roof or in a basement) instead of the spot under or over it on the bot's floor
Vec3 floorAt(const Vec3& p, f32 floorY) { return {p.x, floorY, p.z}; }

// Where to stand to use a map object (on `side` of a window or barrier)
Vec3 windowFace(const World& world, const WindowSpot& w, f32 side) { return w.center + w.axis * (side * (w.halfDepth + tuningOf<WindowTuning>(world).vaultReach * 0.5f)); } // const-ok: half way into reach
Vec3 barrierFace(const World& world, const BarrierSpot& b, f32 side) {
    const f32 half = b.axis.x != 0.0f ? b.halfExtents.x : b.halfExtents.z;
    return b.center + b.axis * (side * (half + tuningOf<BarrierTuning>(world).barrierReach * 0.5f)); // const-ok: half way into reach
}
// The nearest window within botWindowRadius where `want(window, mySide)` holds
template <class Want>
u32 nearWindow(const World& world, const Pawn& pawn, Want want) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = tuningOf<BotTuning>(world).botWindowRadius * tuningOf<BotTuning>(world).botWindowRadius;
    for (u32 i = 0; i < s.windowCount; ++i) {
        const WindowSpot& w = s.windows[i];
        const f32 d2 = flatDistance2(w.center, pawn.position);
        if (d2 < bestD2 && w.user == kNoSlot && want(w, windowSide(w, pawn.position))) best = i, bestD2 = d2;
    }
    return best;
}

template <class Want>
u32 nearBarrier(const World& world, const Pawn& pawn, Want want) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = tuningOf<BotTuning>(world).botWindowRadius * tuningOf<BotTuning>(world).botWindowRadius;
    for (u32 i = 0; i < s.barrierCount; ++i) {
        const BarrierSpot& b = s.barriers[i];
        const f32 d2 = flatDistance2(b.center, pawn.position);
        if (d2 < bestD2 && b.user == kNoSlot && want(b, barrierSide(b, pawn.position))) best = i, bestD2 = d2;
    }
    return best;
}

// One rule per ability (M5 tunes them): the chase target where the ability helps
u8 abilityButton(const World& world, u32 self, const Pawn& pawn) {
    const WorldState& s = world.state;
    const PlayerSlot& p = s.slots[self];
    if (!isTagger(p) || p.botTask != BotTask::Chase || !p.abilityReady.ready(s.tick) || p.setId >= world.tables.sets.size()) return 0;
    const Pawn* prey = p.botTarget != kNoSlot ? playerPawn(s, p.botTarget) : nullptr;
    if (!prey) return 0;
    const CharacterSet& set = world.tables.sets[p.setId];
    const Vec3 to{prey->position.x - pawn.position.x, 0.0f, prey->position.z - pawn.position.z};
    const f32 d = std::sqrt(mealkit::lengthSq(to));
    const f32 ahead = d > 0.01f ? (to.x * p.aim.x + to.z * p.aim.z) / d : 0.0f; // const-ok: zero length
    bool use = false;
    switch (set.ability) {
    case AbilityKind::Firewall: use = d < set.abilityRange * 0.8f && ahead > 0.8f; break;             // const-ok: the wall lands past them
    case AbilityKind::FrostField: use = d < set.abilitySize * 0.8f; break;                            // const-ok: well inside
    case AbilityKind::Blink: use = d > set.abilityRange * 0.5f && d < set.abilityRange && ahead > 0.9f; break; // const-ok: far, straight ahead
    case AbilityKind::VineSnare: use = d > 3.0f && d < set.abilityRange * 0.75f && ahead > 0.95f; break; // const-ok: not point blank
    case AbilityKind::Gust: use = d < set.abilityRange * 0.7f && ahead > 0.8f; break;                   // const-ok: well inside the cone
    case AbilityKind::Decoy: use = d > set.abilityAmount; break;                                        // const-ok: far enough to confuse
    case AbilityKind::Toll: use = d > set.abilityRange * 0.3f && d < set.abilityRange; break;           // const-ok: not yet caught
    case AbilityKind::SealNote: use = d < set.abilityRange && ahead > 0.7f; break;                      // const-ok: seal what they run to
    }
    return use ? kButtonSecondary : 0;
}

// Shadow Step: fleeing a tagger that isn't close yet, crouch until it kicks in, then keep crouching (that's the run)
u8 shadowButton(const World& world, u32 self) {
    const WorldState& s = world.state;
    const PlayerSlot& p = s.slots[self];
    if (p.botTask != BotTask::Flee || !hasPerk(world, self, PerkEffect::ShadowStep)) return 0;
    if (!p.shadow.ready(s.tick)) return kButtonCrouch;
    return p.exhaust == 0 && nearestTaggerDistance(s, self) > tuningOf<BotTuning>(world).botFleeRadius * 0.5f ? kButtonCrouch : 0; // const-ok: half the flee radius
}

// Dead Hard when a tagger is about to swing at a vulnerable runner
u8 deadHardButton(const World& world, u32 self) {
    const PlayerSlot& p = world.state.slots[self];
    if (!hasPerk(world, self, PerkEffect::DeadHard) || p.health != Health::Vulnerable || !p.running || p.exhaust > 0) return 0;
    return nearestTaggerDistance(world.state, self) < tuningOf<AttackTuning>(world).attackRange * 1.2f ? kButtonPerk : 0; // const-ok: just outside reach
}

void think(World& world, u32 self, const Pawn& pawn) {
    const BotTuning& tBot = tuningOf<BotTuning>(world);
    const InfoTuning& tInfo = tuningOf<InfoTuning>(world);
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    p.botThink.start(s.tick, tBot.botThink.value + s.rng.below(tBot.botThink.value / 2 + 1));
    const u32 keptCauldron = p.botTask == BotTask::Stir ? p.botTarget : kNoSlot; // the cauldron it was heading for
    p.botTarget = kNoSlot;
    p.botTask = BotTask::Wander;
    if (p.role == Role::Escaped) { // a statue blocks the nearest tagger
        f32 d2 = 0.0f;
        const u32 hunter = nearest(world, self, pawn, d2, [](const PlayerSlot& o, u32) { return isTagger(o); });
        p.botGoal = feetOf(pawn);
        if (hunter != kNoSlot && d2 < tBot.botStatueRadius * tBot.botStatueRadius) {
            const Pawn* h = playerPawn(s, hunter);
            p.botTask = BotTask::Block;
            p.botTarget = hunter;
            p.botGoal = floorAt(h->position + s.slots[hunter].aim * tBot.botStatueAhead, h->position.y - h->mover.halfHeight);
        }
    } else if (isTagger(p)) {
        f32 downD2 = 0.0f, upD2 = 0.0f;
        const u32 downed = nearest(world, self, pawn, downD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health == Health::Downed; });
        const u32 standing = nearest(world, self, pawn, upD2, [&](const PlayerSlot& o, u32 slot) {
            if (!isSurvivor(o) || o.health == Health::Downed || (o.immuneFrom == self && !o.immune.ready(s.tick))) return false;
            const Pawn* op = playerPawn(s, slot);
            return op && (crowStage(s, slot) >= 3 || canSee(world, pawn, *op)); // const-ok: the crows' last stage gives them away
        });
        // Grab the downed when it's at least as close as anyone standing (or nobody is)
        const bool grab = downed != kNoSlot && (standing == kNoSlot || downD2 <= upD2);
        p.botTarget = grab ? downed : standing;
        p.botTask = p.botTarget == kNoSlot ? BotTask::Wander : grab ? BotTask::Grab : BotTask::Chase;
        const Pawn* prey = p.botTarget == kNoSlot ? nullptr : playerPawn(s, p.botTarget);
        p.botGoal = prey ? feetOf(*prey) : wanderSpot(world, pawn);
        if (p.botTask == BotTask::Wander) { // nobody in sight: listen, then track
            u32 heard = kNoSlot;
            f32 heardD2 = 0.0f;
            for (u32 i = 0; i < s.cauldronCount; ++i) {
                const CauldronSpot& c = s.cauldrons[i];
                const f32 d2 = flatDistance2(c.position, pawn.position);
                const bool stirred = c.user != kNoSlot && d2 <= tBot.botHearRadius * tBot.botHearRadius;
                const bool blew = c.failedAt != 0 && s.tick + 1 < c.failedAt + tBot.botHearTime.value;
                if ((stirred || blew || !c.revealed.ready(s.tick)) && (heard == kNoSlot || d2 < heardD2)) heard = i, heardD2 = d2;
            }
            // A loud noise notification (fast vault, a failed check ...) is news too: the newest one in hearing range
            u32 noise = kNoSlot;
            for (u32 i = 0; i < kMaxNoises; ++i) {
                const NoiseSpot& n = s.noises[i];
                if (n.born == 0 || s.tick + 1 >= n.born + tInfo.noiseLife.value) continue;
                if (flatDistance2(n.position, pawn.position) > tBot.botHearRadius * tBot.botHearRadius) continue;
                if (noise == kNoSlot || n.born > s.noises[noise].born) noise = i;
            }
            if (heard != kNoSlot) {
                p.botTask = BotTask::Investigate;
                p.botTarget = heard;
                p.botGoal = floorAt(s.cauldrons[heard].position, s.cauldrons[heard].position.y);
            } else if (noise != kNoSlot) {
                p.botTask = BotTask::Investigate;
                p.botTarget = kNoSlot;
                p.botGoal = floorAt(s.noises[noise].position, s.noises[noise].position.y);
            } else {
                u32 bestBorn = 0;
                bool found = false;
                Vec3 at;
                for (auto [id, f] : s.footprints) {
                    if (!footprintVisibleTo(world, f, self) || flatDistance2(f.position, pawn.position) > tBot.botTrackRadius * tBot.botTrackRadius) continue;
                    if (!found || f.born > bestBorn) bestBorn = f.born, at = f.position, found = true;
                }
                if (found) {
                    p.botTask = BotTask::Track;
                    p.botGoal = at;
                }
            }
        }
        f32 kickD2 = 0.0f;
        const u32 kick = nearestKickable(world, pawn, kickD2);
        if (kick != kNoSlot && !grab && standing == kNoSlot) {
            p.botTask = BotTask::Kick;
            p.botTarget = kick;
            p.botGoal = floorAt(s.cauldrons[kick].position, s.cauldrons[kick].position.y);
        } else if (p.botTask == BotTask::Chase || p.botTask == BotTask::Grab || p.botTask == BotTask::Wander) {
            // The goal across a raised barrier close by: break it (the nav grid doesn't know barriers). Prey across a window: vault
            const Vec3 at = p.botGoal;
            const u32 w = nearWindow(world, pawn, [&](const WindowSpot& win, f32 side) { return windowSide(win, at) != side; });
            const u32 b = nearBarrier(world, pawn, [&](const BarrierSpot& bar, f32 side) {
                return bar.state == BarrierState::Raised && barrierSide(bar, at) != side;
            });
            if (b != kNoSlot) {
                p.botTask = BotTask::Break;
                p.botTarget = b;
                p.botGoal = floorAt(barrierFace(world, s.barriers[b], barrierSide(s.barriers[b], pawn.position)), s.barriers[b].center.y - s.barriers[b].halfExtents.y);
            } else if (w != kNoSlot && prey && p.botTask == BotTask::Chase) {
                p.botTask = BotTask::Vault;
                p.botTarget = w;
                p.botGoal = floorAt(windowFace(world, s.windows[w], windowSide(s.windows[w], pawn.position)), s.windows[w].center.y * 2.0f - s.windows[w].top); // const-ok: window floor = centre mirrored below the top
            }
        }
    } else if (p.health == Health::Downed) {
        f32 d2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        p.botTask = BotTask::Flee;
        p.botGoal = hunter != kNoSlot ? fleeSpot(world, pawn, pawnAt(s, hunter)) : feetOf(pawn);
    } else {
        f32 d2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        // Inside the terror radius a tagger counts only if it can be seen coming this way (facing within ~60 degrees)
        bool seen = false;
        if (hunter != kNoSlot && d2 < tInfo.terrorRadius * tInfo.terrorRadius && canSee(world, pawn, *playerPawn(s, hunter))) {
            const Vec3 h = pawnAt(s, hunter);
            const Vec3 toMe{pawn.position.x - h.x, 0.0f, pawn.position.z - h.z};
            const f32 len = std::sqrt(mealkit::lengthSq(toMe));
            const Vec3 aim = s.slots[hunter].aim;
            seen = len > 0.01f && (toMe.x * aim.x + toMe.z * aim.z) > 0.5f * len; // const-ok: zero length; cos 60 degrees
        }
        if (hunter != kNoSlot && (d2 < tBot.botFleeRadius * tBot.botFleeRadius || seen)) {
            p.botTask = BotTask::Flee;
            const Vec3 h = pawnAt(s, hunter);
            p.botGoal = fleeSpot(world, pawn, h);
            const u32 bar = nearBarrier(world, pawn, [&](const BarrierSpot& b, f32 side) {
                return (b.state == BarrierState::Down && barrierSide(b, h) != side) || (b.state == BarrierState::Raised && barrierSide(b, h) == side);
            });
            const u32 win = nearWindow(world, pawn, [&](const WindowSpot& w, f32 side) { return windowSide(w, h) == side; });
            if (bar != kNoSlot) {
                p.botTask = s.barriers[bar].state == BarrierState::Down ? BotTask::Raise : BotTask::Pass;
                p.botTarget = bar;
                p.botGoal = floorAt(barrierFace(world, s.barriers[bar], barrierSide(s.barriers[bar], pawn.position)), s.barriers[bar].center.y - s.barriers[bar].halfExtents.y);
            } else if (win != kNoSlot) {
                p.botTask = BotTask::Vault;
                p.botTarget = win;
                p.botGoal = floorAt(windowFace(world, s.windows[win], windowSide(s.windows[win], pawn.position)), s.windows[win].center.y * 2.0f - s.windows[win].top); // const-ok: window floor = centre mirrored below the top
            }
        } else if (const u32 gate = nearestGate(world, pawn, true); gate != kNoSlot) {
            p.botTask = BotTask::Exit;
            p.botTarget = gate;
            p.botGoal = floorAt(s.gates[gate].center, s.gates[gate].center.y - s.gates[gate].halfExtents.y);
        } else if (const u32 shut = s.gatesPowered ? nearestGate(world, pawn, false) : kNoSlot; shut != kNoSlot) {
            p.botTask = BotTask::Gate;
            p.botTarget = shut;
            p.botGoal = floorAt(s.gates[shut].center, s.gates[shut].center.y - s.gates[shut].halfExtents.y);
        } else if (s.hatchOpen) {
            p.botTask = BotTask::Hatch;
            p.botGoal = s.hatchSpots[s.hatch];
        } else if ((p.botTarget = nearestFreeCauldron(world, self, pawn, keptCauldron)) != kNoSlot) {
            p.botTask = BotTask::Stir;
            p.botGoal = floorAt(s.cauldrons[p.botTarget].position, s.cauldrons[p.botTarget].position.y);
        } else {
            p.botGoal = wanderSpot(world, pawn);
        }
        if (p.botTask != BotTask::Raise && p.botTask != BotTask::Pass && p.botTask != BotTask::Vault) {
            const Vec3 goal = p.botGoal;
            const u32 bar = nearBarrier(world, pawn, [&](const BarrierSpot& b, f32 side) {
                return b.state == BarrierState::Raised && barrierSide(b, goal) != side;
            });
            if (bar != kNoSlot) { // the way to the goal crosses a raised barrier: pass through it first
                p.botTask = BotTask::Pass;
                p.botTarget = bar;
                p.botGoal = floorAt(barrierFace(world, s.barriers[bar], barrierSide(s.barriers[bar], pawn.position)), s.barriers[bar].center.y - s.barriers[bar].halfExtents.y);
            }
        }
    }
    p.botRepath = true;
}

} // namespace

mealkit::sim::MoveIntent botIntent(World& world, u32 self, const Pawn& pawn, u32& pathBudget) {
    const AttackTuning& tAttack = tuningOf<AttackTuning>(world);
    const BotTuning& tBot = tuningOf<BotTuning>(world);
    const CauldronTuning& tCauldron = tuningOf<CauldronTuning>(world);
    const PawnTuning& tPawn = tuningOf<PawnTuning>(world);
    const SwapTuning& tSwap = tuningOf<SwapTuning>(world);
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    const Vec3 feet = feetOf(pawn);
    // A raise or break hold in progress: keep holding until it's done (or the sim cancels it)
    if (p.action == Action::Raise || p.action == Action::Break) {
        p.botButtons = interactButtons(p);
        return {};
    }
    // Crossed the window or barrier of the task (or the barrier isn't down any more): decide again now
    bool rethink = p.botThink.ready(s.tick);
    if (p.botTask == BotTask::Vault && p.botTarget < s.windowCount)
        rethink |= windowSide(s.windows[p.botTarget], pawn.position) != windowSide(s.windows[p.botTarget], p.botGoal);
    if ((p.botTask == BotTask::Pass || p.botTask == BotTask::Break) && p.botTarget < s.barrierCount)
        rethink |= barrierSide(s.barriers[p.botTarget], pawn.position) != barrierSide(s.barriers[p.botTarget], p.botGoal) ||
                   s.barriers[p.botTarget].state != BarrierState::Raised;
    if (p.botTask == BotTask::Raise && p.botTarget < s.barrierCount) rethink |= s.barriers[p.botTarget].state != BarrierState::Down;
    if (rethink && !scripted(p)) think(world, self, pawn);
    p.botButtons = 0;
    p.botStir = 0;
    if (p.role == Role::Escaped && (p.statueLook == kNoSlot || p.botTask != BotTask::Block)) return {};

    // Where the task is (a player, a cauldron, a gate), and acting on it once in reach
    const Pawn* target = nullptr;
    Vec3 targetAt = p.botGoal;
    bool direct = false; // close enough to head straight at it
    switch (p.botTask) {
    case BotTask::Chase:
    case BotTask::Grab:
        target = p.botTarget != kNoSlot ? playerPawn(s, p.botTarget) : nullptr;
        if (target) targetAt = target->position;
        break;
    case BotTask::Gate:
    case BotTask::Exit:
        if (p.botTarget < s.gateCount) targetAt = s.gates[p.botTarget].center;
        break;
    case BotTask::Stir:
    case BotTask::Kick:
        if (p.botTarget < s.cauldronCount) targetAt = s.cauldrons[p.botTarget].position;
        break;
    case BotTask::Vault:
    case BotTask::Hatch:
    case BotTask::Raise:
    case BotTask::Pass:
    case BotTask::Break: targetAt = p.botGoal; break;
    default: break;
    }
    const Vec3 to{targetAt.x - pawn.position.x, 0.0f, targetAt.z - pawn.position.z};
    const f32 d2 = mealkit::lengthSq(to);
    if (p.botTask != BotTask::Wander && p.botTask != BotTask::Flee && d2 > 0.0001f) p.aim = to / std::sqrt(d2); // const-ok: zero length
    constexpr f32 kWell = 0.8f; // const-ok: act well inside a reach (squared distances below use it squared)
    switch (p.botTask) {
    case BotTask::Grab:
        if (target && d2 < tSwap.swapRange * tSwap.swapRange * kWell) {
            p.botButtons |= interactButtons(p);
            mealkit::sim::MoveIntent follow; // keeps up with a crawler; standing on top of the ghost body is fine
            if (d2 > tPawn.pawnRadius * tPawn.pawnRadius) follow.wish = p.aim;
            return follow;
        }
        break;
    case BotTask::Chase: {
        const f32 reach = tAttack.attackRange * tBot.botAttackReach;
        if (target && d2 < reach * reach) p.botButtons |= kButtonPrimary;
        break;
    }
    case BotTask::Gate: // keep holding once opening (the gate's user is me then, so the query no longer offers it)
        if ((p.action == Action::Gate && p.actionTarget == p.botTarget) || gateQuery(world, self) == p.botTarget) {
            p.botButtons |= kButtonPrimary;
            return {};
        }
        break;
    case BotTask::Hatch:
        if (hatchQuery(world, self)) {
            p.botButtons |= kButtonFast | kButtonFastHeld;
            return {};
        }
        break;
    case BotTask::Vault:
    case BotTask::Raise:
    case BotTask::Pass:
    case BotTask::Break:
        if (d2 < tPawn.pawnRadius * tPawn.pawnRadius * 4.0f) { // const-ok: at the spot (two radii)
            p.botButtons |= interactButtons(p);
            return {};
        }
        break;
    case BotTask::Kick:
        if (d2 < tCauldron.cauldronRange * tCauldron.cauldronRange * kWell) {
            p.botButtons |= interactButtons(p);
            return {};
        }
        break;
    case BotTask::Stir:
        if (d2 < tCauldron.cauldronRange * tCauldron.cauldronRange * kWell) {
            p.botButtons |= interactButtons(p);
            // Stir: circle at botStirRate. Reverse check: turn the new way botReaction after the flip, except botSkillMiss percent
            // of the checks, which they never answer (they keep circling the old way)
            i32 dir = p.stirDir;
            if (p.skillStart != 0) {
                if (p.botSkillFor != p.skillStart) {
                    p.botSkillFor = p.skillStart;
                    p.botSkillMiss = s.rng.below(100) < tBot.botSkillMiss; // const-ok: percent
                }
                if (s.tick + 1 >= p.skillStart && (p.botSkillMiss || s.tick + 1 - p.skillStart < tBot.botReaction.value)) dir = -p.stirDir;
            }
            const f32 units = tCauldron.botStirRate * 360.0f / (static_cast<f32>(std::max(world.tickRate, 1u)) * kStirTurnUnit); // const-ok: degrees in a turn
            p.botStir = dir * static_cast<i32>(units + 0.5f); // const-ok: rounding
            return {};
        }
        break;
    default: break;
    }
    direct = (((p.botTask == BotTask::Chase || p.botTask == BotTask::Grab) && target) || p.botTask == BotTask::Exit) &&
             d2 < tBot.botChaseDirect * tBot.botChaseDirect && clearLine(world, pawn, targetAt);

    if (p.botRepath && pathBudget > 0) {
        --pathBudget;
        p.botRepath = false;
        u32 count = 0;
        if (!world.nav.empty())
            mealkit::sim::findPath(world.nav, world.navSearch, feet, p.botGoal, p.botPath.data(), kBotPathPoints, count, tBot.botPathExpand);
        if (count == 0) { // no grid or no path: head straight for the goal
            p.botPath[0] = p.botGoal;
            count = 1;
        }
        p.botPathCount = count;
        p.botPathNext = 0;
    }

    // Close to the target: straight at them. Else the next waypoint (reached within half a meter)
    Vec3 goal = feet;
    if (direct) {
        goal = targetAt;
    } else {
        constexpr f32 kReach2 = 0.25f; // const-ok: waypoint reach distance squared
        while (p.botPathNext < p.botPathCount) {
            const Vec3 w = p.botPath[p.botPathNext];
            if (flatDistance2(w, feet) > kReach2) {
                goal = w;
                break;
            }
            ++p.botPathNext;
        }
        if (p.botPathNext >= p.botPathCount && p.botTask != BotTask::Wander && p.botTask != BotTask::Flee) goal = targetAt; // last stretch
    }
    // The next waypoint lies across a raised barrier close by (the nav grid doesn't know barriers, and the goal itself may be on
    // this side, the path only cutting through): survivors pass it, taggers break it, then think again on the other side
    if (!direct && p.botTask != BotTask::Pass && p.botTask != BotTask::Break && p.botPathNext < p.botPathCount) {
        const Vec3 next = goal;
        const u32 bar = nearBarrier(world, pawn, [&](const BarrierSpot& b, f32 side) {
            return b.state == BarrierState::Raised && barrierSide(b, next) != side;
        });
        if (bar != kNoSlot) {
            const BarrierSpot& b = s.barriers[bar];
            p.botTask = isTagger(p) ? BotTask::Break : BotTask::Pass;
            p.botTarget = bar;
            p.botGoal = floorAt(barrierFace(world, b, barrierSide(b, pawn.position)), b.center.y - b.halfExtents.y);
            p.botRepath = true;
            goal = p.botGoal;
        }
    }
    if (world.navDebug) {
        Vec3 from = feet;
        for (u32 k = p.botPathNext; k < p.botPathCount; ++k) {
            mealkit::debug::line(from, p.botPath[k], isTagger(p) ? mealkit::debug::kRed : mealkit::debug::kGreen);
            from = p.botPath[k];
        }
    }
    mealkit::sim::MoveIntent move;
    const Vec3 dir{goal.x - pawn.position.x, 0.0f, goal.z - pawn.position.z};
    const f32 len2 = mealkit::lengthSq(dir);
    if (len2 > 0.01f) move.wish = dir / std::sqrt(len2); // const-ok: stop distance squared
    if ((p.botTask == BotTask::Wander || p.botTask == BotTask::Flee) && mealkit::lengthSq(move.wish) > 0.0f) p.aim = move.wish;
    p.botButtons |= abilityButton(world, self, pawn) | deadHardButton(world, self) | shadowButton(world, self);
    return move;
}

// Map check after the nav bake (log only, no state changes; navSearch is scratch): every cauldron, exit gate and hatch spot must be
// reachable on the nav grid from the first spawn, or bots never get there, and usually players can't either (a broken stair, a door
// too narrow, a step too high)
void warnUnreachable(World& world) {
    if (world.nav.empty() || world.spawns.empty()) return;
    const WorldState& s = world.state;
    const Vec3 from = world.spawns[0] - Vec3{0.0f, world.nav.stepHeight, 0.0f}; // spawn points float about a body's half height up
    std::array<Vec3, kBotPathPoints> path{};
    bool reported = false;
    const auto check = [&](const char* what, u32 i, Vec3 at) {
        u32 count = 0;
        const mealkit::sim::PathResult r =
            mealkit::sim::findPath(world.nav, world.navSearch, from, at, path.data(), kBotPathPoints, count, world.nav.nodeCount());
        if (r == mealkit::sim::PathResult::None) { // an end off the grid: spawn 1 (said once) or this target
            if (world.nav.nearest(from) == mealkit::sim::NavGrid::kNone) {
                if (!reported) MEALKIT_WARN("Map check: spawn 1 (%.1f, %.1f, %.1f) is not on the nav grid", from.x, from.y, from.z);
                reported = true;
            } else
                MEALKIT_WARN("Map check: %s %u at (%.1f, %.1f, %.1f) has no nav grid floor near it", what, i + 1, at.x, at.y, at.z);
        } else if (r != mealkit::sim::PathResult::Found)
            MEALKIT_WARN("Map check: %s %u at (%.1f, %.1f, %.1f) can't be reached from spawn 1 on the nav grid", what, i + 1, at.x, at.y,
                         at.z);
    };
    for (u32 i = 0; i < s.cauldronCount; ++i) check("cauldron", i, floorAt(s.cauldrons[i].position, s.cauldrons[i].position.y));
    for (u32 i = 0; i < s.gateCount; ++i) check("exit gate", i, floorAt(s.gates[i].center, s.gates[i].center.y - s.gates[i].halfExtents.y));
    for (u32 i = 0; i < s.hatchCount; ++i) check("hatch spot", i, s.hatchSpots[i]);

    // Walkable floors cut off from spawn 1 (flood fill over 8 neighbors within stepHeight, like findPath): an upper floor whose stair
    // doesn't connect, a pit with no way in, but also roofs. Patches under navReportCells are left out (ledges, tops of crates)
    const mealkit::sim::NavGrid& g = world.nav;
    const u32 start = g.nearest(from);
    if (start == mealkit::sim::NavGrid::kNone) return;
    std::vector<u32> region(g.nodeCount(), mealkit::sim::NavGrid::kNone);
    std::vector<u32> queue;
    u32 regions = 0;
    const auto fill = [&](u32 seed, Vec3& sum, u32& cells) {
        queue.assign(1, seed);
        region[seed] = regions;
        sum = {};
        cells = 0;
        for (size_t q = 0; q < queue.size(); ++q) {
            const u32 n = queue[q];
            sum += g.position(n);
            ++cells;
            const i32 cx = static_cast<i32>(g.cellX(n)), cz = static_cast<i32>(g.cellZ(n));
            for (i32 dz = -1; dz <= 1; ++dz)
                for (i32 dx = -1; dx <= 1; ++dx) {
                    const i32 x = cx + dx, z = cz + dz;
                    if ((dx == 0 && dz == 0) || x < 0 || z < 0 || x >= static_cast<i32>(g.width) || z >= static_cast<i32>(g.depth)) continue;
                    const u32 m = g.layerNear(static_cast<u32>(x), static_cast<u32>(z), g.height[n], g.stepHeight);
                    if (m == mealkit::sim::NavGrid::kNone || region[m] != mealkit::sim::NavGrid::kNone) continue;
                    region[m] = regions;
                    queue.push_back(m);
                }
        }
        ++regions;
    };
    Vec3 sum;
    u32 cells = 0;
    fill(start, sum, cells);
    // A pit: a cut-off area you can drop into from spawn 1's area (a floor within pitReach cells higher than a step, open air between;
    // a steep bank between them isn't walkable itself) but not walk out of: players and bots fall in and stay there
    const auto pitEntry = [&](u32 k, Vec3& at) {
        const Vec3 pk = g.position(k);
        const i32 cx = static_cast<i32>(g.cellX(k)), cz = static_cast<i32>(g.cellZ(k));
        const i32 reach = static_cast<i32>(tuningOf<BotTuning>(world).pitReach);
        for (i32 dz = -reach; dz <= reach; ++dz)
            for (i32 dx = -reach; dx <= reach; ++dx) {
                const i32 x = cx + dx, z = cz + dz;
                if ((dx == 0 && dz == 0) || x < 0 || z < 0 || x >= static_cast<i32>(g.width) || z >= static_cast<i32>(g.depth)) continue;
                for (u32 l = 0; l < g.layers; ++l) {
                    const u32 n = g.node(static_cast<u32>(x), static_cast<u32>(z), l);
                    if (!g.walkable(n) || region[n] != 0 || g.height[n] <= pk.y + g.stepHeight) continue;
                    const Vec3 pn = g.position(n);
                    const f32 mid = g.height[n] + tuningOf<BotTuning>(world).pitProbeHeight; // across at body height, then down into the pit
                    mealkit::physics::RayHit hit;
                    if (world.physics.castRay({pn.x, mid, pn.z}, {pk.x - pn.x, 0.0f, pk.z - pn.z}, hit)) continue;
                    const f32 drop = mid - pk.y + g.stepHeight;
                    if (!world.physics.castRay({pk.x, mid, pk.z}, {0.0f, -drop, 0.0f}, hit)) continue;
                    if (std::abs(mid - drop * hit.fraction - pk.y) > g.stepHeight) continue; // something in between catches you
                    at = pk;
                    return true;
                }
            }
        return false;
    };
    for (u32 n = 0; n < g.nodeCount(); ++n) {
        if (!g.walkable(n) || region[n] != mealkit::sim::NavGrid::kNone) continue;
        fill(n, sum, cells);
        Vec3 pit;
        bool trapped = false;
        for (const u32 k : queue)
            if ((trapped = pitEntry(k, pit))) break;
        if (trapped) {
            MEALKIT_WARN("Map check: a pit of %u cells at (%.1f, %.1f, %.1f): you can fall in from spawn 1's area but not walk out", cells, pit.x,
                         pit.y, pit.z);
            continue;
        }
        if (cells < tuningOf<BotTuning>(world).navReportCells) continue;
        const Vec3 c = sum * (1.0f / static_cast<f32>(cells)); // const-ok: average
        // info, not a warning: roof tops and mound tops are such areas on purpose
        MEALKIT_INFO("Map check: a walkable area of %u cells around (%.1f, %.1f, %.1f) can't be reached from spawn 1", cells, c.x, c.y, c.z);
    }
}

} // namespace fusetag
