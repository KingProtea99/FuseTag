// Bots v2 (docs/ROADMAP.md M5). Taggers only chase survivors they can see (botSight, not behind walls); with nobody in sight they
// go to a cauldron being stirred within botHearRadius, one that blew up in a failed check within botHearTime (heard map-wide) or one
// Boil Over reveals, else follow the freshest footprint they can see within botTrackRadius, else wander and open cabinets.
// Survivors flee a tagger within botFleeRadius, or one they can see coming their way inside the terror radius. Statues stand in front of the nearest
// tagger within botStatueRadius (botStatueAhead along where it looks) to block it.
// Bot brain on the nav grid (also drives players whose input has kButtonAuto: --bot and headless tests).
// Every botThink ticks a bot picks a task (with some jitter, which is also its reaction time), then follows a nav path to it:
//   tagger:   Grab the nearest downed survivor (hold interact) when it's at least as close as anyone standing, else Chase the
//             nearest survivor it may hit: straight at them when close, attack (held: lunge) when in reach and in front.
//             A survivor immune to it stirring nearer than that (within botKickRadius): Kick their cauldron
//   survivor: Flee a tagger inside botFleeRadius; else Heal an injured survivor within botHealRadius; else with all three herbs
//             Stir at the nearest free cauldron (hitting the timing check botReaction into the zone, missing botSkillMiss %), or Kick the nearest one in
//             use within botKickRadius when none is free; else Pickup a dropped herb
//             it needs, or Gather at the nearest source of a missing herb with stock; else Wander
//   map objects: a tagger whose prey is across a window or a raised barrier nearby Vaults it or Breaks it, and Opens cabinets it
//             passes (not opened within botCabinetRecheck) when no prey is close; a fleeing survivor near an empty cabinet Hides in it
//             (botHideChance per decision, comes out after botHideTime), near a barrier with the tagger across it Raises it
//             (a raised one on the tagger's side it Passes), near a window with the tagger on its side Vaults it. Any survivor whose
//             way to its goal crosses a raised barrier nearby Passes it. A started cabinet, raise or break hold is kept to the end,
//             and crossing a window or barrier makes the bot decide again at once
//   abilities: a chasing tagger uses its set's ability by one rule each (abilityButton); a vulnerable runner with Dead Hard presses it
//             when a tagger comes within reach
//   downed:   Flee (crawl) from the nearest tagger. Escaped (statues): stand still (M5 makes them block taggers)
// Bots see everyone (no hidden information yet). Paths are searched in slot order, at most botPathsPerTick per tick.
// The bot's buttons are state (PlayerSlot::botButtons), read by the systems through heldButtons().
#include "sim/Systems.h"

#include "mealkit/core/DetMath.h"
#include "mealkit/debug/DebugDraw.h"

#include <algorithm>
#include <cmath>

namespace fusetag {
namespace {

// What a bot presses for "interact" (it acts on whatever it stands at): survivors the primary button (heal, gather, stir) and Space
// (vault, cabinet, barrier); taggers Space (grab, kick, break). Their attack is the primary button, set by the Chase task only.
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
    const Tuning& t = world.tuning;
    mealkit::Pcg32& rng = world.state.rng;
    const Vec3 feet = feetOf(pawn);
    Vec3 best = feet;
    f32 bestD2 = -1.0f;
    for (u32 i = 0; i < t.botFleeSamples; ++i) {
        const f32 angle = rng.range(-mealkit::kDetPi, mealkit::kDetPi);
        const Vec3 at = clampToArena(world, feet + Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * t.botFleeDistance);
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
    const f32 dist = rng.range(0.5f, 1.0f) * world.tuning.botWanderRadius; // const-ok: at least half the radius
    return clampToArena(world, feetOf(pawn) + Vec3{mealkit::detSin(angle), 0.0f, mealkit::detCos(angle)} * dist);
}

// Center of the nearest source in the map of a herb the slot still needs, with stock (kNoSlot if none). The source the bot already
// heads for counts as botKeepTarget times its distance, so two sources at about the same distance don't swap every think
u32 nearestSource(const World& world, u32 self, const Pawn& pawn, u32 keep) {
    const WorldState& s = world.state;
    const u8 missing = static_cast<u8>(neededHerbs(world, self) & ~s.slots[self].herbs);
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.herbSpotCount; ++i) {
        const HerbSpot& spot = s.herbSpots[i];
        if (spot.stock == 0 || (missing & (1u << spot.herb)) == 0) continue;
        f32 d2 = flatDistance2(spot.position, pawn.position);
        if (i == keep) d2 *= world.tuning.botKeepTarget * world.tuning.botKeepTarget;
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

u32 nearestFreeCauldron(const World& world, u32 self, const Pawn& pawn) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        const CauldronSpot& c = s.cauldrons[i];
        if ((c.user != kNoSlot && c.user != self) || !c.lockout.ready(s.tick)) continue;
        const f32 d2 = flatDistance2(c.position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

// The nearest cauldron someone else stirs within botKickRadius (and that stirrer passes `who`), kNoSlot if none
template <class Who>
u32 nearestBusyCauldron(const World& world, u32 self, const Pawn& pawn, f32& bestD2, Who who) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    bestD2 = world.tuning.botKickRadius * world.tuning.botKickRadius;
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        const CauldronSpot& c = s.cauldrons[i];
        if (c.user == kNoSlot || c.user == self || !who(s.slots[c.user])) continue;
        const f32 d2 = flatDistance2(c.position, pawn.position);
        if (d2 < bestD2) best = i, bestD2 = d2;
    }
    return best;
}

// A dropped herb the slot needs (pool slot, kNoSlot if none) and where it lies
u32 nearestDropped(const World& world, u32 self, const Pawn& pawn, Vec3& at) {
    const WorldState& s = world.state;
    const u8 missing = static_cast<u8>(neededHerbs(world, self) & ~s.slots[self].herbs);
    u32 best = kNoSlot;
    f32 bestD2 = 0.0f;
    for (auto [id, herb] : s.dropped) {
        if ((missing & (1u << herb.herb)) == 0) continue;
        const f32 d2 = flatDistance2(herb.position, pawn.position);
        if (best == kNoSlot || d2 < bestD2) best = id.slot, bestD2 = d2, at = herb.position;
    }
    return best;
}

bool clearLine(const World& world, const Pawn& pawn, const Vec3& to);

// Within botSight and not behind a wall
bool canSee(const World& world, const Pawn& pawn, const Pawn& other) {
    const f32 r = world.tuning.botSight;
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
// multi-floor maps (a source on a roof, a cabinet in a basement) instead of the spot under or over it on the bot's floor
Vec3 floorAt(const Vec3& p, f32 floorY) { return {p.x, floorY, p.z}; }

// Where to stand to use a map object (on `side` of a window or barrier, in front of a cabinet door)
Vec3 windowFace(const World& world, const WindowSpot& w, f32 side) { return w.center + w.axis * (side * (w.halfDepth + world.tuning.vaultReach * 0.5f)); } // const-ok: half way into reach
Vec3 barrierFace(const World& world, const BarrierSpot& b, f32 side) {
    const f32 half = b.axis.x != 0.0f ? b.halfExtents.x : b.halfExtents.z;
    return b.center + b.axis * (side * (half + world.tuning.barrierReach * 0.5f)); // const-ok: half way into reach
}
Vec3 doorFace(const World& world, const CabinetSpot& c) {
    return c.center + c.front * (c.halfDepth + world.tuning.pawnRadius + world.tuning.cabinetRange * 0.25f); // const-ok: as sim/Cabinets.cpp
}

// The nearest window within botWindowRadius where `want(window, mySide)` holds
template <class Want>
u32 nearWindow(const World& world, const Pawn& pawn, Want want) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = world.tuning.botWindowRadius * world.tuning.botWindowRadius;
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
    f32 bestD2 = world.tuning.botWindowRadius * world.tuning.botWindowRadius;
    for (u32 i = 0; i < s.barrierCount; ++i) {
        const BarrierSpot& b = s.barriers[i];
        const f32 d2 = flatDistance2(b.center, pawn.position);
        if (d2 < bestD2 && b.user == kNoSlot && want(b, barrierSide(b, pawn.position))) best = i, bestD2 = d2;
    }
    return best;
}

template <class Want>
u32 nearCabinet(const World& world, const Pawn& pawn, f32 radius, Want want) {
    const WorldState& s = world.state;
    u32 best = kNoSlot;
    f32 bestD2 = radius * radius;
    for (u32 i = 0; i < s.cabinetCount; ++i) {
        const CabinetSpot& c = s.cabinets[i];
        const f32 d2 = flatDistance2(doorFace(world, c), pawn.position);
        if (d2 < bestD2 && c.user == kNoSlot && want(c)) best = i, bestD2 = d2;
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
    return p.exhaust == 0 && nearestTaggerDistance(s, self) > world.tuning.botFleeRadius * 0.5f ? kButtonCrouch : 0; // const-ok: half the flee radius
}

// Dead Hard when a tagger is about to swing at a vulnerable runner
u8 deadHardButton(const World& world, u32 self) {
    const PlayerSlot& p = world.state.slots[self];
    if (!hasPerk(world, self, PerkEffect::DeadHard) || p.health != Health::Vulnerable || !p.running || p.exhaust > 0) return 0;
    return nearestTaggerDistance(world.state, self) < world.tuning.attackRange * 1.2f ? kButtonPerk : 0; // const-ok: just outside reach
}

void think(World& world, u32 self, const Pawn& pawn) {
    const Tuning& t = world.tuning;
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    p.botThink.start(s.tick, t.botThink.value + s.rng.below(t.botThink.value / 2 + 1));
    const u32 keptSource = p.botTask == BotTask::Gather ? p.botTarget : kNoSlot; // the source it was heading for
    p.botTarget = kNoSlot;
    p.botTask = BotTask::Wander;
    if (p.role == Role::Escaped) { // a statue blocks the nearest tagger
        f32 d2 = 0.0f;
        const u32 hunter = nearest(world, self, pawn, d2, [](const PlayerSlot& o, u32) { return isTagger(o); });
        p.botGoal = feetOf(pawn);
        if (hunter != kNoSlot && d2 < t.botStatueRadius * t.botStatueRadius) {
            const Pawn* h = playerPawn(s, hunter);
            p.botTask = BotTask::Block;
            p.botTarget = hunter;
            p.botGoal = floorAt(h->position + s.slots[hunter].aim * t.botStatueAhead, h->position.y - h->mover.halfHeight);
        }
    } else if (hidden(p)) { // in a cabinet: stay for botHideTime, then come out (sim: hold interact)
        p.botTask = BotTask::Hide;
        p.botTarget = p.cabinet;
        p.botGoal = feetOf(pawn);
        if (p.botSince == 0) p.botSince = s.tick + 1;
    } else if (isTagger(p)) {
        f32 downD2 = 0.0f, upD2 = 0.0f;
        const u32 downed = nearest(world, self, pawn, downD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health == Health::Downed; });
        const u32 standing = nearest(world, self, pawn, upD2, [&](const PlayerSlot& o, u32 slot) {
            if (!isSurvivor(o) || o.health == Health::Downed || hidden(o) || (o.immuneFrom == self && !o.immune.ready(s.tick))) return false;
            const Pawn* op = playerPawn(s, slot);
            return op && canSee(world, pawn, *op);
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
                const bool stirred = c.user != kNoSlot && d2 <= t.botHearRadius * t.botHearRadius;
                const bool blew = c.failedAt != 0 && s.tick + 1 < c.failedAt + t.botHearTime.value;
                if ((stirred || blew || !c.revealed.ready(s.tick)) && (heard == kNoSlot || d2 < heardD2)) heard = i, heardD2 = d2;
            }
            // A loud noise notification (fast vault, running into a cabinet ...) is news too: the newest one in hearing range
            u32 noise = kNoSlot;
            for (u32 i = 0; i < kMaxNoises; ++i) {
                const NoiseSpot& n = s.noises[i];
                if (n.born == 0 || s.tick + 1 >= n.born + t.noiseLife.value) continue;
                if (flatDistance2(n.position, pawn.position) > t.botHearRadius * t.botHearRadius) continue;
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
                    if (!footprintVisibleTo(world, f, self) || flatDistance2(f.position, pawn.position) > t.botTrackRadius * t.botTrackRadius) continue;
                    if (!found || f.born > bestBorn) bestBorn = f.born, at = f.position, found = true;
                }
                if (found) {
                    p.botTask = BotTask::Track;
                    p.botGoal = at;
                }
            }
        }
        f32 kickD2 = 0.0f;
        const u32 kick = nearestBusyCauldron(world, self, pawn, kickD2, [&](const PlayerSlot& o) { return o.immuneFrom == self && !o.immune.ready(s.tick); });
        if (kick != kNoSlot && !grab && (standing == kNoSlot || kickD2 < upD2)) {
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
        // Nobody close to chase: check cabinets on the way
        const f32 close = t.botFleeRadius;
        if ((p.botTask == BotTask::Wander || (p.botTask == BotTask::Chase && upD2 > close * close))) {
            const u32 c = nearCabinet(world, pawn, t.botCabinetRadius, [&](const CabinetSpot& cab) {
                return cab.openedAt == 0 || s.tick + 1 > cab.openedAt + t.botCabinetRecheck.value;
            });
            if (c != kNoSlot) {
                p.botTask = BotTask::Open;
                p.botTarget = c;
                p.botGoal = floorAt(doorFace(world, s.cabinets[c]), s.cabinets[c].floor);
            }
        }
    } else if (p.health == Health::Downed) {
        f32 d2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        p.botTask = BotTask::Flee;
        p.botGoal = hunter != kNoSlot ? fleeSpot(world, pawn, pawnAt(s, hunter)) : feetOf(pawn);
    } else {
        f32 d2 = 0.0f, hurtD2 = 0.0f;
        const u32 hunter = nearestTagger(world, self, pawn, d2);
        const u32 hurt = nearest(world, self, pawn, hurtD2, [](const PlayerSlot& o, u32) { return isSurvivor(o) && o.health != Health::Healthy && !hidden(o); });
        Vec3 dropAt;
        // Inside the terror radius a tagger counts only if it can be seen coming this way (facing within ~60 degrees)
        bool seen = false;
        if (hunter != kNoSlot && d2 < t.terrorRadius * t.terrorRadius && canSee(world, pawn, *playerPawn(s, hunter))) {
            const Vec3 h = pawnAt(s, hunter);
            const Vec3 toMe{pawn.position.x - h.x, 0.0f, pawn.position.z - h.z};
            const f32 len = std::sqrt(mealkit::lengthSq(toMe));
            const Vec3 aim = s.slots[hunter].aim;
            seen = len > 0.01f && (toMe.x * aim.x + toMe.z * aim.z) > 0.5f * len; // const-ok: zero length; cos 60 degrees
        }
        if (hunter != kNoSlot && (d2 < t.botFleeRadius * t.botFleeRadius || seen)) {
            p.botTask = BotTask::Flee;
            const Vec3 h = pawnAt(s, hunter);
            p.botGoal = fleeSpot(world, pawn, h);
            const u32 cab = nearCabinet(world, pawn, t.botWindowRadius, [](const CabinetSpot& c) { return c.occupant == kNoSlot; });
            const u32 bar = nearBarrier(world, pawn, [&](const BarrierSpot& b, f32 side) {
                return (b.state == BarrierState::Down && barrierSide(b, h) != side) || (b.state == BarrierState::Raised && barrierSide(b, h) == side);
            });
            const u32 win = nearWindow(world, pawn, [&](const WindowSpot& w, f32 side) { return windowSide(w, h) == side; });
            if (cab != kNoSlot && s.rng.below(100) < t.botHideChance) { // const-ok: percent
                p.botTask = BotTask::Hide;
                p.botTarget = cab;
                p.botGoal = floorAt(doorFace(world, s.cabinets[cab]), s.cabinets[cab].floor);
            } else if (bar != kNoSlot) {
                p.botTask = s.barriers[bar].state == BarrierState::Down ? BotTask::Raise : BotTask::Pass;
                p.botTarget = bar;
                p.botGoal = floorAt(barrierFace(world, s.barriers[bar], barrierSide(s.barriers[bar], pawn.position)), s.barriers[bar].center.y - s.barriers[bar].halfExtents.y);
            } else if (win != kNoSlot) {
                p.botTask = BotTask::Vault;
                p.botTarget = win;
                p.botGoal = floorAt(windowFace(world, s.windows[win], windowSide(s.windows[win], pawn.position)), s.windows[win].center.y * 2.0f - s.windows[win].top); // const-ok: window floor = centre mirrored below the top
            }
        } else if (hurt != kNoSlot && hurtD2 < t.botHealRadius * t.botHealRadius) {
            p.botTask = BotTask::Heal;
            p.botTarget = hurt;
            p.botGoal = feetOf(*playerPawn(s, hurt));
        } else if (hasAllHerbs(world, self) && (p.botTarget = nearestFreeCauldron(world, self, pawn)) != kNoSlot) {
            p.botTask = BotTask::Stir;
            p.botGoal = floorAt(s.cauldrons[p.botTarget].position, s.cauldrons[p.botTarget].position.y);
        } else if (f32 kd2 = 0.0f; hasAllHerbs(world, self) &&
                   (p.botTarget = nearestBusyCauldron(world, self, pawn, kd2, [](const PlayerSlot&) { return true; })) != kNoSlot) {
            p.botTask = BotTask::Kick;
            p.botGoal = floorAt(s.cauldrons[p.botTarget].position, s.cauldrons[p.botTarget].position.y);
        } else if ((p.botTarget = nearestDropped(world, self, pawn, dropAt)) != kNoSlot) {
            p.botTask = BotTask::Pickup;
            p.botGoal = floorAt(dropAt, dropAt.y);
        } else if ((p.botTarget = nearestSource(world, self, pawn, keptSource)) != kNoSlot) {
            p.botTask = BotTask::Gather;
            p.botGoal = floorAt(s.herbSpots[p.botTarget].position, s.herbSpots[p.botTarget].position.y);
        } else {
            p.botGoal = wanderSpot(world, pawn);
        }
        if (p.botTask != BotTask::Hide && p.botTask != BotTask::Raise && p.botTask != BotTask::Pass && p.botTask != BotTask::Vault) {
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
    const Tuning& t = world.tuning;
    WorldState& s = world.state;
    PlayerSlot& p = s.slots[self];
    const Vec3 feet = feetOf(pawn);
    // A cabinet, raise or break hold in progress: keep holding until it's done (or the sim cancels it)
    if (p.action == Action::Enter || p.action == Action::Open || p.action == Action::Raise || p.action == Action::Break) {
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
    if (!hidden(p)) p.botSince = 0;
    if (hidden(p)) {
        if (p.botSince != 0 && s.tick + 1 >= p.botSince + t.botHideTime.value) p.botButtons |= interactButtons(p);
        return {};
    }

    // Where the task is (a player, a source, a cauldron), and acting on it once in reach
    const Pawn* target = nullptr;
    Vec3 targetAt = p.botGoal;
    bool direct = false; // close enough to head straight at it
    switch (p.botTask) {
    case BotTask::Chase:
    case BotTask::Grab:
    case BotTask::Heal:
        target = p.botTarget != kNoSlot ? playerPawn(s, p.botTarget) : nullptr;
        if (target) targetAt = target->position;
        break;
    case BotTask::Gather:
        if (p.botTarget < s.herbSpotCount) targetAt = s.herbSpots[p.botTarget].position;
        break;
    case BotTask::Stir:
    case BotTask::Kick:
        if (p.botTarget < s.cauldronCount) targetAt = s.cauldrons[p.botTarget].position;
        break;
    case BotTask::Vault:
    case BotTask::Hide:
    case BotTask::Open:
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
        if (target && d2 < t.swapRange * t.swapRange * kWell) {
            p.botButtons |= interactButtons(p);
            mealkit::sim::MoveIntent follow; // keeps up with a crawler; standing on top of the ghost body is fine
            if (d2 > t.pawnRadius * t.pawnRadius) follow.wish = p.aim;
            return follow;
        }
        break;
    case BotTask::Chase: {
        const f32 reach = t.attackRange * t.botAttackReach;
        if (target && d2 < reach * reach) p.botButtons |= kButtonPrimary;
        break;
    }
    case BotTask::Heal:
        if (target && d2 < t.healRange * t.healRange * kWell) {
            p.botButtons |= interactButtons(p);
            return {};
        }
        break;
    case BotTask::Gather:
        if (d2 < t.gatherRange * t.gatherRange * kWell) {
            p.botButtons |= interactButtons(p);
            return {};
        }
        break;
    case BotTask::Vault:
    case BotTask::Hide:
    case BotTask::Open:
    case BotTask::Raise:
    case BotTask::Pass:
    case BotTask::Break:
        if (d2 < t.pawnRadius * t.pawnRadius * 4.0f) { // const-ok: at the spot (two radii)
            p.botButtons |= interactButtons(p);
            return {};
        }
        break;
    case BotTask::Kick:
        if (d2 < t.cauldronRange * t.cauldronRange * kWell) {
            p.botButtons |= interactButtons(p);
            return {};
        }
        break;
    case BotTask::Stir:
        if (d2 < t.cauldronRange * t.cauldronRange * kWell) {
            p.botButtons |= interactButtons(p);
            // Stir: circle at botStirRate. Reverse check: turn the new way botReaction after the flip, except botSkillMiss percent
            // of the checks, which they never answer (they keep circling the old way)
            i32 dir = p.stirDir;
            if (p.skillStart != 0) {
                if (p.botSkillFor != p.skillStart) {
                    p.botSkillFor = p.skillStart;
                    p.botSkillMiss = s.rng.below(100) < t.botSkillMiss; // const-ok: percent
                }
                if (s.tick + 1 >= p.skillStart && (p.botSkillMiss || s.tick + 1 - p.skillStart < t.botReaction.value)) dir = -p.stirDir;
            }
            const f32 units = t.botStirRate * 360.0f / (static_cast<f32>(std::max(world.tickRate, 1u)) * kStirTurnUnit); // const-ok: degrees in a turn
            p.botStir = dir * static_cast<i32>(units + 0.5f); // const-ok: rounding
            return {};
        }
        break;
    default: break;
    }
    direct = (p.botTask == BotTask::Chase || p.botTask == BotTask::Grab || p.botTask == BotTask::Heal) && target &&
             d2 < t.botChaseDirect * t.botChaseDirect && clearLine(world, pawn, targetAt);

    if (p.botRepath && pathBudget > 0) {
        --pathBudget;
        p.botRepath = false;
        u32 count = 0;
        if (!world.nav.empty())
            mealkit::sim::findPath(world.nav, world.navSearch, feet, p.botGoal, p.botPath.data(), kBotPathPoints, count, t.botPathExpand);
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
    if (t.navDebug) {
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

} // namespace fusetag
