#include "sim/World.h"

#include "sim/Systems.h"

#include "mealkit/core/Hash.h"
#include "mealkit/core/Log.h"
#include "mealkit/core/Profile.h"
#include "mealkit/scene/SceneParts.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fusetag {
namespace {

using mealkit::physics::BodyDesc;
using mealkit::physics::Motion;
namespace scene = mealkit::scene;

} // namespace

// A static box for a game object that blocks (window sill, cabinet, raised barrier)
mealkit::physics::BodyId staticBox(World& world, const Vec3& center, const Vec3& halfExtents) {
    BodyDesc d;
    d.motion = Motion::Static;
    d.position = center;
    d.friction = world.tuning.solidFriction;
    return world.physics.createBox(halfExtents, d);
}

namespace {

// The scene's collision objects (static: box, or the model's convex hull), terrain, spawn points, match area.
// Game object kinds (sim/Objects.h) are read here with scene::readObject<T>(entity).
void loadScene(World& world, const scene::Scene& scene, mealkit::asset::ModelCache& models) {
    bool arena = false;
    for (const scene::Entity& e : scene.entities) {
        if (e.is(scene::kTypeSolid)) {
            BodyDesc d;
            d.motion = Motion::Static;
            d.position = e.position;
            d.rotation = e.rotation;
            d.friction = world.tuning.solidFriction;
            const mealkit::asset::Model* model = e.model.empty() ? nullptr : models.get(e.model);
            if (model) {
                std::vector<Vec3> points;
                points.reserve(model->hullPoints.size());
                for (const Vec3& p : model->hullPoints)
                    points.push_back({p.x * e.scale.x, p.y * e.scale.y, p.z * e.scale.z});
                world.physics.createConvexHull(points.data(), static_cast<u32>(points.size()), d);
            } else {
                world.physics.createBox(e.scale * 0.5f, d);
            }
        } else if (e.is(scene::kTypeTerrain)) { // heightmap (rotation ignored: terrain is axis-aligned)
            const mealkit::asset::Terrain* terrain = models.terrain(scene::terrainFile(e));
            if (!terrain) continue;
            const mealkit::asset::Heightmap& map = terrain->map;
            std::vector<f32> heights;
            mealkit::asset::terrainHeights(map, e.scale.y, heights);
            BodyDesc d;
            d.position = e.position;
            d.friction = world.tuning.solidFriction;
            const f32 cells = static_cast<f32>(map.size - 1);
            world.physics.createHeightField(heights.data(), map.size, e.scale * -0.5f, e.scale.x / cells, e.scale.z / cells, d);
        } else if (e.is(scene::kTypeSpawn)) {
            world.spawns.push_back(e.position);
        } else if (e.is<HerbSource>()) {
            const HerbSource o = scene::readObject<HerbSource>(e);
            const u32 herb = world.tables.herbs.find(o.herb.id);
            if (herb == mealkit::kNoRow) {
                MEALKIT_WARN("Herb source '%s' names no herb in tables/herbs.table ('%s') - skipped", e.name.c_str(), o.herb.id.c_str());
                continue;
            }
            if (world.state.herbSpotCount >= kMaxSources) {
                MEALKIT_WARN("More than %u herb sources - '%s' skipped", kMaxSources, e.name.c_str());
                continue;
            }
            HerbSpot& spot = world.state.herbSpots[world.state.herbSpotCount++];
            spot.position = e.position;
            spot.herb = herb;
            spot.maxStock = std::min(o.stock, kMaxStock);
            spot.stock = spot.maxStock;
            spot.respawn = o.respawn.value;
        } else if (e.is<StatueSpot>()) {
            const StatueSpot o = scene::readObject<StatueSpot>(e);
            const u32 look = world.tables.statues.find(o.look.id);
            if (look == mealkit::kNoRow) {
                MEALKIT_WARN("Statue '%s' names no look in tables/statues.table ('%s') - skipped", e.name.c_str(), o.look.id.c_str());
                continue;
            }
            addDecorStatue(world, e.position, look);
        } else if (e.is<Cauldron>()) {
            if (world.state.cauldronCount >= kMaxCauldrons) {
                MEALKIT_WARN("More than %u cauldrons - '%s' skipped", kMaxCauldrons, e.name.c_str());
                continue;
            }
            world.state.cauldrons[world.state.cauldronCount++].position = e.position;
        } else if (e.is<VaultWindow>()) {
            if (world.state.windowCount >= kMaxWindows) continue;
            const scene::Bounds b = scene::areaBounds(e);
            const Vec3 half = (b.max - b.min) * 0.5f;
            WindowSpot& w = world.state.windows[world.state.windowCount++];
            w.center = (b.min + b.max) * 0.5f;
            const bool alongX = half.x < half.z; // crossed over the thin side
            w.axis = alongX ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 0.0f, 1.0f};
            w.halfDepth = alongX ? half.x : half.z;
            w.halfWidth = alongX ? half.z : half.x;
            w.top = b.max.y;
            staticBox(world, w.center, half);
        } else if (e.is<Cabinet>()) {
            if (world.state.cabinetCount >= kMaxCabinets) continue;
            const scene::Bounds b = scene::areaBounds(e);
            const Vec3 half = (b.max - b.min) * 0.5f;
            CabinetSpot& c = world.state.cabinets[world.state.cabinetCount++];
            c.center = (b.min + b.max) * 0.5f;
            c.floor = b.min.y;
            switch (scene::readObject<Cabinet>(e).door) {
            case Facing::North: c.front = {0.0f, 0.0f, 1.0f}; break;
            case Facing::South: c.front = {0.0f, 0.0f, -1.0f}; break;
            case Facing::East: c.front = {1.0f, 0.0f, 0.0f}; break;
            case Facing::West: c.front = {-1.0f, 0.0f, 0.0f}; break;
            }
            c.halfDepth = c.front.x != 0.0f ? half.x : half.z;
            staticBox(world, c.center, half);
        } else if (e.is<Barrier>()) {
            if (world.state.barrierCount >= kMaxBarriers) continue;
            const scene::Bounds b = scene::areaBounds(e);
            BarrierSpot& g = world.state.barriers[world.state.barrierCount++];
            g.center = (b.min + b.max) * 0.5f;
            g.halfExtents = (b.max - b.min) * 0.5f;
            g.axis = g.halfExtents.x < g.halfExtents.z ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 0.0f, 1.0f};
        } else if (e.is<TestLoadout>()) {
            const TestLoadout o = scene::readObject<TestLoadout>(e);
            World::TestSeat seat;
            seat.slot = o.slot;
            seat.start = o.start;
            auto find = [](const auto& table, const std::string& id) { return id.empty() ? kNoSlot : table.find(id); };
            seat.set = find(world.tables.sets, o.set.id);
            seat.taggerPerk = find(world.tables.perks, o.taggerPerk.id);
            seat.mobilityPerk = find(world.tables.perks, o.mobilityPerk.id);
            seat.wildcardPerk = find(world.tables.perks, o.wildcardPerk.id);
            seat.plain = o.plain;
            world.testSeats.push_back(seat);
        } else if (e.is<MatchArea>() && !arena) {
            const scene::Bounds b = scene::areaBounds(e);
            world.arenaMin = b.min;
            world.arenaMax = b.max;
            arena = true;
        }
    }
    if (!arena) {
        MEALKIT_WARN("Scene has no MatchArea - using a default 60 m area");
        world.arenaMin = {-30.0f, -10.0f, -30.0f}; // const-ok: safe value for scenes without an area
        world.arenaMax = {30.0f, 20.0f, 30.0f};    // const-ok: safe value for scenes without an area
    }
    world.zoneCount = scene::placeParts(world.systems, world.state.parts, scene).of("RuleZone");
    world.physics.optimize();
}

u32 firstPerk(const World& world, PerkSlot kind) {
    for (u32 i = 0; i < world.tables.perks.size(); ++i)
        if (world.tables.perks[i].slot == kind) return i;
    return kNoSlot;
}

u32 randomPerk(World& world, PerkSlot kind) {
    u32 count = 0;
    for (u32 i = 0; i < world.tables.perks.size(); ++i) count += world.tables.perks[i].slot == kind ? 1u : 0u;
    if (count == 0) return kNoSlot;
    u32 pick = world.state.rng.below(count);
    for (u32 i = 0; i < world.tables.perks.size(); ++i)
        if (world.tables.perks[i].slot == kind && pick-- == 0) return i;
    return kNoSlot;
}

u32 validPerk(const World& world, u32 index, PerkSlot kind) {
    return index < world.tables.perks.size() && world.tables.perks[index].slot == kind ? index : firstPerk(world, kind);
}

} // namespace

void World::reset(u64 seed, u32 humans, const Tuning& tuningValue, const GameTables& tableData, const std::vector<Loadout>& loadouts,
                  const mealkit::systems::Composition& composition, const scene::Scene& scene, mealkit::asset::ModelCache& models,
                  u32 tickRateValue, u32 physicsThreads) {
    physics.init(4096, physicsThreads);
    tickRate = tickRateValue ? tickRateValue : 30u;
    tickDt = 1.0f / static_cast<f32>(tickRate);
    tuning = tuningValue;
    tables = tableData;
    rules = matchRules(tuning);
    physics.setGravity(tuning.gravity);
    physics.setContactEvents(tuning.impactSpeed, tuning.impactsPerTick);
    spawns.clear();
    testSeats.clear();
    zoneCount = 0;
    state = WorldState{};
    events.clear();

    // Module composition and flow rows (before loadScene, which fills the zone and timer components)
    std::vector<std::string> errors;
    if (systems.setup(composition, {"Player", "RuleZone", "RuleTimer"}, state.parts, errors)) systems.setFlow(tables.flow, errors);
    for (const std::string& error : errors) MEALKIT_ERROR("%s", error.c_str());

    // Fixed body creation order: scene → characters (slot order). Herb sources and cauldrons in scene order
    state.dropped.init(mealkit::session::kMaxPlayers * 3 * 2); // const-ok: three herbs per player, twice over
    state.footprints.init(512);   // const-ok: six runners, a footprint every 0.3 s for up to ~10 s
    state.firewalls.init(mealkit::session::kMaxPlayers);
    state.frostZones.init(mealkit::session::kMaxPlayers);
    state.vines.init(mealkit::session::kMaxPlayers * 2); // const-ok: a couple in flight per player
    state.decoys.init(mealkit::session::kMaxPlayers);    // const-ok: one running per tagger is plenty
    loadScene(*this, scene, models);
    nav = mealkit::sim::bakeNavGrid(physics, arenaMin, arenaMax, tuning.nav); // only static scene bodies exist now
    state.rng = mealkit::Pcg32(seed ^ 0x9E3779B97F4A7C15ull, 11); // const-ok: stream constants
    state.humanCount = std::min(humans, mealkit::session::kMaxPlayers);
    state.playerCount = std::max(state.humanCount, std::min(tuning.botFill, mealkit::session::kMaxPlayers));
    const u32 setCount = std::max(tables.sets.size(), 1u);
    for (u32 i = 0; i < state.playerCount; ++i) {
        PlayerSlot& p = state.slots[i];
        p.connected = true;
        p.bot = i >= state.humanCount;
        // Loadout copy: people send theirs; bots pick a set and a perk of each kind at random. A perk of the wrong kind becomes
        // the first perk of the right kind
        Loadout l;
        bool pinned = false; // a plain test seat with a set draws nothing at random
        for (const TestSeat& seat : testSeats) pinned |= seat.slot == i && seat.plain && seat.set != kNoSlot;
        if (i < loadouts.size() && !p.bot) {
            l = loadouts[i];
        } else if (!pinned) {
            l.set = state.rng.below(setCount);
            l.taggerPerk = randomPerk(*this, PerkSlot::Tagger);
            l.mobilityPerk = randomPerk(*this, PerkSlot::Mobility);
            l.wildcardPerk = randomPerk(*this, PerkSlot::Wildcard);
        }
        for (const TestSeat& seat : testSeats) {
            if (seat.slot != i) continue; // test arenas: any seat, people too
            if (seat.set != kNoSlot) l.set = seat.set;
            if (seat.taggerPerk != kNoSlot) l.taggerPerk = seat.taggerPerk;
            if (seat.mobilityPerk != kNoSlot) l.mobilityPerk = seat.mobilityPerk;
            if (seat.wildcardPerk != kNoSlot) l.wildcardPerk = seat.wildcardPerk;
        }
        p.setId = l.set < setCount ? l.set : 0u;
        p.taggerPerk = validPerk(*this, l.taggerPerk, PerkSlot::Tagger);
        p.mobilityPerk = validPerk(*this, l.mobilityPerk, PerkSlot::Mobility);
        p.wildcardPerk = validPerk(*this, l.wildcardPerk, PerkSlot::Wildcard);
        for (const TestSeat& seat : testSeats)
            if (seat.slot == i && seat.plain) { // base rule tests: no perks, no ability
                p.plain = true;
                p.taggerPerk = p.mobilityPerk = p.wildcardPerk = kNoSlot;
            }
        systems.place(state.parts, "Player", i, 0);
    }
    state.pawns.init(mealkit::session::kMaxPlayers * 2); // a removed character and its replacement can coexist within one tick
    resetRound(*this);
    respawnPawns(*this);
    state.pawns.endTick();
    sensePawns(*this);
    startMatch(*this);
    events.clear(); // spawn events of the first characters aren't sent
    systems.clearEvents();
}

void World::setTuning(const Tuning& value) {
    tuning = value;
    rules = matchRules(tuning);
    physics.setGravity(tuning.gravity);
}

void World::step(const mealkit::session::TickInputs& tickInputs) {
    MEALKIT_ZONE("World::step");
    for (u32 i = 0; i < mealkit::session::kMaxPlayers; ++i) inputs[i] = GameInput{};
    for (u32 i = 0; i < state.humanCount; ++i) std::memcpy(&inputs[i], tickInputs.players[i].bytes, sizeof(GameInput));
    events.clear();

    applyCommands(*this, tickInputs); // confirmed commands: player index → send order
    updateMatch(*this);               // waiting → countdown → playing → round end → results
    respawnPawns(*this);
    movePawns(*this);
    moveDecor(*this);  // decoration statues (damped like standing ones)
    updatePush(*this); // taps of the primary button push what stands in front (a velocity on top of this tick's movement)
    physics.step(tickDt, 2); // splits a tick into 2 physics substeps for stability
    for (const mealkit::physics::ContactEvent& c : physics.contacts())
        events.push(makeEvent(EventKind::Impact, kNoPlayer, c.point, c.speed));
    removeFallenPawns(*this);
    sensePawns(*this);
    senseDecor(*this);
    runRules(*this);
    updateAttacks(*this); // taggers swing: hits and downs
    updateGrabs(*this);   // taggers grab the downed: role swaps
    // Hold interactions start in this order (the first that applies wins): grab, heal, gather, stir, kick
    updateHealing(*this);   // survivors heal each other
    updateGathering(*this); // herb sources: gather, refill; dropped herbs: pick up, return
    updateCauldrons(*this); // stir, timing checks, kicks, escapes
    updateWindows(*this);   // vaults (and the scripted move of barrier passes)
    updateCabinets(*this);  // hide, leave, open → catch
    updateBarriers(*this);  // raise → stun, pass, break
    updateStatues(*this);   // escaped players pick their look
    updateHealth(*this);    // recovery timers
    updateInfo(*this);      // running, footprints, exhaustion
    updatePerks(*this);     // perk triggers (Dash, Shadow Step, Dead Hard, ...)
    updateAbilities(*this); // tagger abilities and what they left in the world
    checkMatchEnd(*this);
    // End of tick: delete bodies of characters removed this tick, and put ones created this tick into iteration from the next tick
    state.pawns.endTick([this](Pawn& pawn) { mealkit::sim::destroyMover(physics, pawn.mover); });
    state.dropped.endTick();
    state.footprints.endTick();
    state.firewalls.endTick([this](FireWall& wall) { physics.destroy(wall.body); });
    state.frostZones.endTick();
    state.vines.endTick();
    state.decoys.endTick();
    ++state.tick;
}

u64 World::hash() const {
    mealkit::Hasher h;
    mealkit::reflect::hashStruct(mealkit::reflect::typeOf<WorldState>(), &state, h); // all declared state fields
    physics.hashState(h);
    return h.value;
}

bool aliveInRound(const PlayerSlot& slot) { return slot.connected && slot.role != Role::Escaped; }
bool isTagger(const PlayerSlot& slot) { return slot.connected && slot.role == Role::Tagger; }
bool isSurvivor(const PlayerSlot& slot) { return slot.connected && slot.role == Role::Survivor; }

u32 survivorsLeft(const WorldState& state) {
    u32 n = 0;
    for (u32 slot = 0; slot < state.playerCount; ++slot) n += isSurvivor(state.slots[slot]) ? 1u : 0u;
    return n;
}

f32 recoverFraction(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    const u32 total = p.health == Health::Downed       ? world.tuning.downedToVulnerable.value
                      : p.health == Health::Vulnerable ? world.tuning.vulnerableToHealthy.value
                                                       : 0u;
    if (total == 0) return 0.0f;
    return 1.0f - static_cast<f32>(std::min(p.recover, total)) / static_cast<f32>(total);
}

f32 actionFraction(const World& world, u32 slot) {
    const PlayerSlot& p = world.state.slots[slot];
    switch (p.action) {
    case Action::Grab: {
        const u32 total = world.tuning.swapHoldTime.value;
        return total ? std::min(1.0f, static_cast<f32>(p.actionTicks) / static_cast<f32>(total)) : 1.0f;
    }
    case Action::Heal: return p.actionTarget < world.state.playerCount ? recoverFraction(world, p.actionTarget) : 0.0f;
    case Action::Gather: {
        const u32 total = world.tuning.gatherTime.value; // a bot's mission time (a person's mission shows its own progress)
        return total ? std::min(1.0f, static_cast<f32>(p.actionTicks) / static_cast<f32>(total)) : 0.0f;
    }
    case Action::Stir: {
        const u32 total = world.tuning.stirTime.value;
        return total ? std::min(1.0f, static_cast<f32>(p.stir) / static_cast<f32>(total)) : 0.0f;
    }
    case Action::Kick: {
        const u32 total = world.tuning.kickTime.value;
        return total ? std::min(1.0f, static_cast<f32>(p.actionTicks) / static_cast<f32>(total)) : 1.0f;
    }
    case Action::Vault:
    case Action::Pass:
    case Action::Enter: // cabinet motions keep their chosen length (walking or running) in moveTicks
    case Action::Leave: return std::min(1.0f, static_cast<f32>(p.actionTicks) / static_cast<f32>(std::max(p.moveTicks, 1u)));
    case Action::Open:
    case Action::Raise:
    case Action::Break: {
        const Tuning& t = world.tuning;
        const u32 total = p.action == Action::Open    ? t.cabinetOpen.value
                          : p.action == Action::Raise ? t.barrierRaise.value
                                                      : t.barrierBreak.value;
        return total ? std::min(1.0f, static_cast<f32>(p.actionTicks) / static_cast<f32>(total)) : 1.0f;
    }
    case Action::None: break;
    }
    return 0.0f;
}

u8 neededHerbs(const World& world, u32 slot) {
    const u32 set = world.state.slots[slot].setId;
    if (set >= world.tables.sets.size()) return 0;
    const CharacterSet& c = world.tables.sets[set];
    u8 bits = 0;
    for (const auto* ref : {&c.herb1, &c.herb2, &c.herb3})
        if (ref->index < 8) bits |= static_cast<u8>(1u << ref->index); // const-ok: bits in a u8
    return bits;
}

bool hasAllHerbs(const World& world, u32 slot) {
    const u8 need = neededHerbs(world, slot);
    return need != 0 && (world.state.slots[slot].herbs & need) == need;
}

bool hasPerk(const World& world, u32 slot, PerkEffect effect) { return perkOf(world, slot, effect) != nullptr; }

const PerkKind* perkOf(const World& world, u32 slot, PerkEffect effect) {
    const PlayerSlot& p = world.state.slots[slot];
    for (u32 index : {p.taggerPerk, p.mobilityPerk, p.wildcardPerk}) {
        if (index >= world.tables.perks.size()) continue;
        const PerkKind& k = world.tables.perks[index];
        if (k.effect != effect) continue;
        const bool works = k.slot == PerkSlot::Tagger ? isTagger(p) : isSurvivor(p);
        return works ? &k : nullptr;
    }
    return nullptr;
}

bool anyTaggerHas(const World& world, PerkEffect effect) {
    for (u32 slot = 0; slot < world.state.playerCount; ++slot)
        if (hasPerk(world, slot, effect)) return true;
    return false;
}

f32 nearestTaggerDistance(const WorldState& state, u32 slot) {
    const Pawn* me = playerPawn(state, slot);
    f32 best2 = 1e12f; // const-ok: "none"
    if (!me) return 1e6f; // const-ok: "none"
    for (u32 other = 0; other < state.playerCount; ++other) {
        if (other == slot || !isTagger(state.slots[other])) continue;
        const Pawn* t = playerPawn(state, other);
        if (t) best2 = std::min(best2, (t->position.x - me->position.x) * (t->position.x - me->position.x) +
                                           (t->position.z - me->position.z) * (t->position.z - me->position.z));
    }
    return std::sqrt(best2);
}

f32 terrorFraction(const World& world, u32 slot) {
    const WorldState& state = world.state;
    const Pawn* me = playerPawn(state, slot);
    if (!me) return 1e6f; // const-ok: "none"
    f32 best = 1e6f;      // const-ok: "none"
    auto consider = [&](const Vec3& at, f32 radius) {
        const f32 d = std::sqrt((at.x - me->position.x) * (at.x - me->position.x) + (at.z - me->position.z) * (at.z - me->position.z));
        best = std::min(best, d / std::max(radius, 0.01f)); // const-ok: never divide by zero
    };
    for (u32 other = 0; other < state.playerCount; ++other) {
        if (other == slot || !isTagger(state.slots[other])) continue;
        const Pawn* t = playerPawn(state, other);
        if (!t) continue;
        const PerkKind* soft = perkOf(world, other, PerkEffect::SoftStep);
        consider(t->position, world.tuning.terrorRadius - (soft ? soft->amount : 0.0f));
    }
    for (auto [id, d] : state.decoys) consider(d.position, world.tuning.terrorRadius);
    return best;
}

bool lineOfSight(const World& world, const Pawn& from, const Vec3& to) {
    mealkit::physics::RayHit hit;
    const Vec3 d{to.x - from.position.x, 0.0f, to.z - from.position.z};
    if (!world.physics.castRay(from.position, d, hit, from.mover.body)) return true;
    for (auto [id, other] : world.state.pawns)
        if (pawnOwnsBody(other, hit.body)) return true;
    return false;
}

bool inTerrorRadius(const World& world, u32 slot) {
    return isSurvivor(world.state.slots[slot]) && terrorFraction(world, slot) < 1.0f;
}

bool footprintVisibleTo(const World& world, const Footprint& f, u32 tagger) {
    const PerkKind* eye = perkOf(world, tagger, PerkEffect::HuntersEye);
    const u32 life = eye ? static_cast<u32>(static_cast<f32>(f.life) * eye->amount) : f.life;
    return world.state.tick < f.born + life;
}

bool frozen(const WorldState& state, u32 slot) {
    const PlayerSlot& p = state.slots[slot];
    return !p.hold.ready(state.tick) || !p.stunned.ready(state.tick) || !p.knocked.ready(state.tick);
}
bool hidden(const PlayerSlot& slot) { return slot.cabinet != kNoSlot; }
bool scripted(const PlayerSlot& slot) { return slot.action == Action::Vault || slot.action == Action::Pass; }

u8 heldButtons(const World& world, u32 slot) {
    return botDriven(world, slot) ? world.state.slots[slot].botButtons : world.inputs[slot].buttons;
}

bool botDriven(const World& world, u32 slot) {
    return world.state.slots[slot].bot || (world.inputs[slot].buttons & kButtonAuto) != 0;
}

} // namespace fusetag
