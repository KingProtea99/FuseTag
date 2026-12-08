#include "view/Draw.h"

#include "sim/Interact.h"

#include "mealkit/render/ModelDraw.h"
#include "mealkit/render/SceneLights.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace fusetag {
namespace {

// a → b by k (0..1), channel by channel (RGBA8)
u32 mixColor(u32 a, u32 b, f32 k) {
    u32 out = 0;
    for (u32 shift = 0; shift < 32; shift += 8) {
        const f32 ca = static_cast<f32>((a >> shift) & 0xFFu), cb = static_cast<f32>((b >> shift) & 0xFFu);
        out |= static_cast<u32>(std::lround(ca + (cb - ca) * k)) << shift;
    }
    return out;
}

// A static model, or a box when the model is missing (first run before the art exists, or a bad path)
void addModelOrBox(asset::ModelCache& models, const std::string& file, const Vec3& eye, const render::InstanceData& instance,
                   render::DrawList& out) {
    const asset::Model* model = file.empty() ? nullptr : models.get(file);
    if (!model || model->skinned()) {
        out.add(models.boxMesh(), instance);
        return;
    }
    render::addModel(out, *model, models.pickLod(*model, eye, instance.position, instance.scale), instance);
}

} // namespace

void applyEnvironment(const scene::Environment& env, asset::ModelCache& models, render::FrameParams& frame) {
    frame.sunDirection = env.sunDirection;
    frame.sunColor = env.sunColor;
    frame.skyColor = env.skyColor;
    frame.groundColor = env.groundColor;
    frame.fogColor = env.fogColor;
    frame.fogDensity = env.fogDensity;
    frame.environment = models.environment(env.hdri);
    frame.environmentIntensity = env.hdriIntensity;
    frame.environmentRotation = env.hdriRotation * (3.14159265f / 180.0f);
    frame.post = render::postParams(models, env.post);
}

void applyLights(const scene::Scene& scene, std::vector<render::PointLight>& lights, render::FrameParams& frame) {
    lights.clear();
    render::addSceneLights(scene, lights);
    frame.lights = lights.data();
    frame.lightCount = static_cast<u32>(lights.size());
}

void applyProbes(const scene::Scene& scene, asset::ModelCache& models, std::vector<render::ReflectionProbe>& probes,
                 render::FrameParams& frame) {
    render::probes(models, scene, probes);
    frame.probes = probes.data();
    frame.probeCount = static_cast<u32>(probes.size());
}

void drawScene(const scene::Scene& scene, asset::ModelCache& models, const Vec3& eye, f64 viewTime, render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    for (const scene::Entity& e : scene.entities) {
        if (!scene::visibleInGame(e, &reflect::moduleObjectTypes())) continue; // spawn points/areas are invisible in the game
        if (e.is(scene::kTypeScatter)) { // view-only instances painted in the editor
            render::addScatter(out, models, e, eye);
            continue;
        }
        if (e.is(scene::kTypeTerrain)) {
            if (asset::Terrain* terrain = models.terrain(scene::terrainFile(e)))
                render::addTerrain(out, models, *terrain, e.position, e.scale, e.color, e.flags, eye);
            continue;
        }
        const asset::Model* model = e.model.empty() ? nullptr : models.get(e.model);
        const render::MeshId mesh = model ? models.pickLod(*model, eye, e.position, e.scale) : box;
        if (model) render::addModel(out, *model, mesh, {e.position, e.color, e.rotation, e.scale, e.flags}, scene::animField(e), viewTime);
        else out.add(mesh, {e.position, e.color, e.rotation, e.scale, e.flags});
    }
}

void pawnPositions(const WorldState& previous, const WorldState& current, f32 alpha, std::array<Vec3, session::kMaxPlayers>& at,
                   std::array<bool, session::kMaxPlayers>& has) {
    has = {};
    for (auto [id, pawn] : current.pawns) {
        if (pawn.player >= session::kMaxPlayers) continue;
        const Pawn* before = previous.pawns.get(id); // nullptr when it appeared this tick
        at[pawn.player] = lerp(before ? before->position : pawn.position, pawn.position, alpha);
        has[pawn.player] = true;
    }
}

void drawMapObjects(const WorldState& current, const ViewTuning& look, f64 viewTime, asset::ModelCache& models, render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    const JuiceTuning& j = look.juice;
    for (u32 i = 0; i < current.windowCount; ++i) {
        const WindowSpot& w = current.windows[i];
        const f32 height = (w.top - w.center.y) * 2.0f;
        const Vec3 size = w.axis.x != 0.0f ? Vec3{w.halfDepth * 2.0f, height, w.halfWidth * 2.0f} : Vec3{w.halfWidth * 2.0f, height, w.halfDepth * 2.0f};
        out.add(box, {w.center, j.windowColor.value, Quat{}, size, 0});
    }
    for (u32 i = 0; i < current.cabinetCount; ++i) {
        const CabinetSpot& c = current.cabinets[i];
        const f32 width = 1.0f, height = 2.0f; // const-ok: the graybox cabinet size (Cabinet objects in the scene are 1 x 2 x 0.8)
        const Vec3 body = c.front.x != 0.0f ? Vec3{c.halfDepth * 2.0f, height, width} : Vec3{width, height, c.halfDepth * 2.0f};
        out.add(box, {Vec3{c.center.x, c.floor + height * 0.5f, c.center.z}, j.cabinetColor.value, Quat{}, body, 0});
        // The door: a thin panel on the front, pushed out a little while someone uses it
        const f32 ajar = c.user != kNoSlot ? 0.15f : 0.0f; // const-ok: door gap (m)
        const Vec3 doorAt = Vec3{c.center.x, c.floor + height * 0.5f, c.center.z} + c.front * (c.halfDepth + 0.03f + ajar); // const-ok: on the face
        const Vec3 door = c.front.x != 0.0f ? Vec3{0.05f, height * 0.95f, width * 0.9f} : Vec3{width * 0.9f, height * 0.95f, 0.05f}; // const-ok: panel
        out.add(box, {doorAt, 0xFF2A3440u, Quat{}, door, 0});
    }
    const f32 pulse = 0.5f + 0.5f * std::sin(static_cast<f32>(viewTime) * 3.0f); // const-ok: glow pulse rate
    for (u32 i = 0; i < current.barrierCount; ++i) {
        const BarrierSpot& b = current.barriers[i];
        if (b.state == BarrierState::Raised) {
            out.add(box, {b.center, j.barrierColor.value, Quat{}, b.halfExtents * 2.0f, render::instanceFlash(0, j.barrierGlow * (0.6f + 0.4f * pulse))}); // const-ok: pulse range
        } else if (b.state == BarrierState::Down) {
            const Vec3 rune{b.halfExtents.x * 2.0f, 0.04f, b.halfExtents.z * 2.0f}; // const-ok: flat on the floor
            out.add(box, {Vec3{b.center.x, b.center.y - b.halfExtents.y + 0.02f, b.center.z}, j.barrierRuneColor.value, Quat{}, rune, 0}); // const-ok: just above it
        }
    }
}

void drawEffects(const World& world, const WorldState& current, u32 local, const ViewTuning& look, f64 viewTime, asset::ModelCache& models,
                 render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    const JuiceTuning& j = look.juice;
    const bool mine = local < current.playerCount;
    const bool tagger = mine && current.slots[local].role == Role::Tagger;
    // What the prompts point at (sim/Interact.h): a faint ring on the floor under it, dimmer when it can't be done now
    if (mine) {
        const Pawn* me = playerPawn(current, local);
        const Interactions found = findInteractions(world, local);
        for (const Interaction* i : {&found.primary, &found.quick}) {
            if (i->kind == InteractKind::None || !me) continue;
            const Vec3 feet{i->at.x, me->position.y - me->mover.halfHeight + 0.03f, i->at.z}; // const-ok: just above the floor
            const f32 glow = i->blocked == InteractBlock::None ? j.promptGlow : j.promptBlockedGlow;
            out.add(box, {feet, j.promptColor.value, Quat{}, Vec3{j.promptSize, 0.04f, j.promptSize}, render::instanceFlash(0, glow)}); // const-ok: flat
        }
    }
    const f32 pulse = 0.5f + 0.5f * std::sin(static_cast<f32>(viewTime) * 5.0f); // const-ok: glow pulse rate
    if (tagger) { // footprints and Boil Over: hidden information drawn only for taggers (lockstep: a rendering rule)
        for (auto [id, f] : current.footprints) {
            if (!footprintVisibleTo(world, f, local)) continue;
            out.add(box, {f.position + Vec3{0.0f, j.footprintSize.y * 0.5f, 0.0f}, j.footprintColor.value, Quat{}, j.footprintSize,
                          render::instanceFlash(0, 0.5f)}); // const-ok: glowing
        }
        for (u32 i = 0; i < current.cauldronCount; ++i)
            if (!current.cauldrons[i].revealed.ready(current.tick))
                out.add(box, {current.cauldrons[i].position + Vec3{0.0f, 4.0f, 0.0f}, j.revealColor.value, Quat{}, Vec3{0.4f, 8.0f, 0.4f}, // const-ok: a tall marker
                              render::instanceFlash(0, 0.4f + 0.4f * pulse)}); // const-ok: pulse range
    }
    for (auto [id, w] : current.firewalls) {
        const Quat rot = quatFromAxisAngle({0, 1, 0}, std::atan2(w.facing.x, w.facing.z));
        out.add(box, {w.center, j.firewallColor.value, rot, w.halfExtents * 2.0f, render::instanceFlash(0, 0.4f + 0.3f * pulse)}); // const-ok: flicker
    }
    for (auto [id, z] : current.frostZones)
        out.add(box, {z.center - Vec3{0.0f, 0.85f, 0.0f}, j.frostColor.value, quatFromAxisAngle({0, 1, 0}, 0.785398f), // const-ok: at the feet, a diamond
                      Vec3{z.radius * 1.41f, 0.04f, z.radius * 1.41f}, render::instanceFlash(0, 0.3f)}); // const-ok: the square covering the circle
    for (auto [id, v] : current.vines)
        out.add(box, {v.position, j.vineColor.value, quatFromAxisAngle({0, 1, 0}, std::atan2(v.direction.x, v.direction.z)),
                      Vec3{0.2f, 0.2f, 0.8f}, render::instanceFlash(0, 0.3f)}); // const-ok: a dart
    for (u32 i = 0; i < current.windowCount; ++i) {
        const WindowSpot& w = current.windows[i];
        if (w.sealed.ready(current.tick)) continue;
        const Vec3 bar = w.axis.x != 0.0f ? Vec3{0.1f, 0.1f, w.halfWidth * 2.0f} : Vec3{w.halfWidth * 2.0f, 0.1f, 0.1f}; // const-ok: a thin bar
        out.add(box, {Vec3{w.center.x, w.top + 0.4f, w.center.z}, j.sealColor.value, Quat{}, bar, render::instanceFlash(0, 0.5f)}); // const-ok: above the sill
    }
    // Herb Sense: beacons over the sources of my missing herbs, seen through walls in spirit (always drawn)
    if (mine && hasPerk(world, local, PerkEffect::HerbSense)) {
        const u8 missing = static_cast<u8>(neededHerbs(world, local) & ~current.slots[local].herbs);
        for (u32 i = 0; i < current.herbSpotCount; ++i) {
            const HerbSpot& spot = current.herbSpots[i];
            if ((missing & (1u << spot.herb)) == 0 || spot.stock == 0) continue;
            const u32 color = spot.herb < world.tables.herbs.size() ? world.tables.herbs[spot.herb].color.value : 0xFFFFFFFFu;
            out.add(box, {spot.position + Vec3{0.0f, j.beaconSize.y * 0.5f, 0.0f}, color, Quat{}, j.beaconSize, render::instanceFlash(0, 0.6f)}); // const-ok: bright
        }
    }
}

void drawPickups(const World& world, const WorldState& current, const ViewTuning& look, f64 viewTime, asset::ModelCache& models,
                 render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    const JuiceTuning& j = look.juice;
    const f32 time = static_cast<f32>(viewTime);
    auto herbColor = [&](u32 herb) { return herb < world.tables.herbs.size() ? world.tables.herbs[herb].color.value : 0xFFFFFFFFu; };
    for (u32 i = 0; i < current.herbSpotCount; ++i) {
        const HerbSpot& spot = current.herbSpots[i];
        const Vec3 base = spot.position + Vec3{0.0f, j.sourceSize.y * 0.5f, 0.0f};
        out.add(box, {base, 0xFF404850u, Quat{}, j.sourceSize, 0});
        for (u32 k = 0; k < spot.stock; ++k) { // stock: cubes in a row on the base
            const f32 x = (static_cast<f32>(k) - 0.5f * static_cast<f32>(spot.maxStock - 1)) * j.stockSize * 1.3f; // const-ok: spacing
            const Vec3 at = base + Vec3{x, j.sourceSize.y * 0.5f + j.stockSize * 0.5f, 0.0f};
            out.add(box, {at, herbColor(spot.herb), quatFromAxisAngle({0, 1, 0}, time + static_cast<f32>(k)), Vec3{j.stockSize, j.stockSize, j.stockSize},
                          render::instanceFlash(0, 0.2f)}); // const-ok: a little glow
        }
    }
    for (u32 i = 0; i < current.cauldronCount; ++i) {
        const CauldronSpot& c = current.cauldrons[i];
        if (c.user != kNoSlot) {
            const f32 pulse = 0.5f + 0.5f * std::sin(time * 6.0f); // const-ok: bubbling pulse
            out.add(box, {c.position + Vec3{0.0f, j.pillarSize.y * 0.5f, 0.0f}, j.pillarColor.value, Quat{}, j.pillarSize,
                          render::instanceFlash(0, 0.3f + 0.4f * pulse)}); // const-ok: glow range
        }
        if (!c.lockout.ready(current.tick))
            out.add(box, {c.position + Vec3{0.0f, 0.55f, 0.0f}, j.lockedColor.value, Quat{}, Vec3{1.3f, 0.1f, 1.3f}, 0}); // const-ok: lid on the 1 m body
    }
    for (auto [id, herb] : current.dropped) {
        const f32 bob = j.droppedBob * (0.5f + 0.5f * std::sin(time * 3.0f + static_cast<f32>(id.slot))); // const-ok: bob rate
        out.add(box, {herb.position + Vec3{0.0f, j.droppedSize * 0.5f + bob, 0.0f}, herbColor(herb.herb),
                      quatFromAxisAngle({0, 1, 0}, time * 2.0f), Vec3{j.droppedSize, j.droppedSize, j.droppedSize}, render::instanceFlash(0, 0.3f)}); // const-ok: spin, glow
    }
}

void drawWorld(const World& world, const WorldState& current, const std::array<Vec3, session::kMaxPlayers>& at, const std::array<bool, session::kMaxPlayers>& has,
               u32 local, const ViewTuning& look, const Juice& juice, CharacterView& chars, f64 viewTime, asset::ModelCache& models,
               render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    const asset::Model* fallback = look.pawnModel.empty() ? nullptr : models.get(look.pawnModel); // used when a set names no model
    if (fallback && !fallback->skinned()) fallback = nullptr;
    const i32 set = chars.states.findSet(look.animSet); // one animation set for every form (they share a rig)
    // Animation advances by view time (stops during hitstop like the rest of the view)
    const f32 dt = chars.time < 0.0 ? 0.0f : static_cast<f32>(std::clamp(viewTime - chars.time, 0.0, 0.1));
    chars.time = viewTime;
    chars.events.clear();
    for (u32 slot = 0; slot < session::kMaxPlayers; ++slot) {
        if (!has[slot]) continue;
        const PlayerSlot& p = current.slots[slot];
        if (hidden(p)) continue; // inside a cabinet: nobody sees them (lockstep: a rendering rule only)
        const Color accent = look.playerColors[slot % look.playerColors.size()]; // the player's color: a small sash only
        Color color = accent;
        PawnLook l = juice.look(slot);
        const bool hasSet = p.setId < world.tables.sets.size();
        if (hasSet) color = world.tables.sets[p.setId].color; // the body wears the set's color
        if (p.role == Role::Escaped) { // a statue: no player color, the chosen look (while choosing: me, glowing)
            const u32 rows = world.tables.statues.size();
            if (p.statueLook < rows) {
                const StatueLook& sl = world.tables.statues[p.statueLook];
                out.add(box, {at[slot] + Vec3{0.0f, (sl.size.y - look.pawnSize.y) * 0.5f, 0.0f}, sl.color.value, Quat{}, sl.size, 0});
                continue;
            }
            l.flash = std::max(l.flash, look.juice.statueChoosingFlash);
        }
        const bool tagger = p.role == Role::Tagger;
        const bool downed = p.role == Role::Survivor && p.health == Health::Downed;
        if (tagger) { // the set's tagger form: its own silhouette, a little crimson over the set's color
            l.scale = hasSet ? Vec3{l.scale.x * world.tables.sets[p.setId].taggerScale.x, l.scale.y * world.tables.sets[p.setId].taggerScale.y,
                                    l.scale.z * world.tables.sets[p.setId].taggerScale.z}
                             : l.scale * look.juice.taggerScale;
            color.value = mixColor(color.value, look.juice.taggerColor.value, look.juice.taggerTint);
        } else if (hasSet && p.role == Role::Survivor) {
            const Vec3& s = world.tables.sets[p.setId].survivorScale;
            l.scale = Vec3{l.scale.x * s.x, l.scale.y * s.y, l.scale.z * s.z};
        }
        if (downed) l.scale.y *= look.juice.downedHeight; // lying on the floor (M8: crawl animation)
        const asset::Model* figure = fallback; // the set's own form (tables/sets.table), else the shared model
        if (hasSet) {
            const CharacterSet& form = world.tables.sets[p.setId];
            const std::string& path = tagger ? form.taggerModel : form.survivorModel;
            const asset::Model* own = path.empty() ? nullptr : models.get(path);
            if (own && own->skinned()) figure = own;
        }
        if (figure && set < 0) figure = nullptr;
        if (figure) { // a textured form: its own colors, only a hint of the set's color (and the tagger's crimson)
            color.value = mixColor(Color::rgb(255, 255, 255).value, color.value, look.juice.formTint); // const-ok: white = the texture as it is
            if (tagger) color.value = mixColor(color.value, look.juice.taggerColor.value, look.juice.taggerFormTint);
        }
        if (!figure) { // no art: a box, squashed about the feet
            const Vec3 size{look.pawnSize.x * l.scale.x, look.pawnSize.y * l.scale.y, look.pawnSize.z * l.scale.z};
            const Vec3 center = at[slot] + l.offset + Vec3{0.0f, (size.y - look.pawnSize.y) * 0.5f, 0.0f};
            out.add(box, {center, color.value, l.rotation, size, render::instanceFlash(0, l.flash)});
            out.add(box, {center + Vec3{0.0f, size.y * 0.1f, 0.0f}, accent.value, l.rotation, Vec3{size.x * 1.05f, size.y * 0.1f, size.z * 1.05f}, 0}); // const-ok: a band around the body
            continue;
        }
        // Face the way the character moves (from this frame's interpolated motion), turning smoothly
        f32& yaw = chars.yaw[slot];
        const Vec3 move = juice.velocity(slot);
        const f32 speed = std::sqrt(move.x * move.x + move.z * move.z);
        if (!chars.seen[slot]) chars.anims[slot] = {};
        chars.seen[slot] = true;
        if (speed > 0.5f) { // const-ok: below this the character keeps facing where it was going
            const f32 want = std::atan2(move.x, move.z);
            f32 d = want - yaw;
            while (d > 3.14159265f) d -= 6.28318531f;
            while (d < -3.14159265f) d += 6.28318531f;
            yaw += d * std::min(1.0f, look.turnSpeed * dt);
        }
        asset::AnimParams& params = chars.params[slot];
        params.set("speed", speed);
        params.set("air", std::fabs(move.y) > 1.5f); // const-ok: rising or falling fast
        params.set("fuming", tagger && !p.hold.ready(current.tick));
        params.set("hiding", downed); // placeholder pose until the crawl animation (M8)
        params.set("cheer", current.flow.phase == MatchPhase::RoundEnd && p.escapeOrder > 0);
        if (juice.attacked(slot)) params.trigger("shove");
        chars.fired.clear();
        asset::updateAnim(chars.states, set, figure->clips, chars.anims[slot], params, dt, &chars.fired);
        for (std::string& e : chars.fired) chars.events.emplace_back(std::move(e), at[slot]);
        asset::animPose(chars.states, figure->skeleton, figure->clips, chars.anims[slot], chars.pose);
        asset::skinPalette(figure->skeleton, chars.pose, chars.palette);
        // The model faces glTF +Z, which the importer's z flip (glTF is right-handed) turns into -Z: turn it half way round
        const Quat facing = quatFromAxisAngle({0, 1, 0}, yaw + 3.14159265f);
        const Vec3 feet = at[slot] + l.offset - Vec3{0.0f, look.footOffset, 0.0f};
        out.addSkinned(figure->lods[0], {feet, color.value, normalize(facing * l.rotation), l.scale, render::instanceFlash(0, l.flash)},
                       chars.palette.data(), static_cast<u32>(chars.palette.size()));
        // The player's color: a thin sash around the waist (the body wears the set's colors)
        const Vec3 band{look.pawnSize.x * l.scale.x * 0.5f, look.pawnSize.y * l.scale.y * 0.06f, look.pawnSize.z * l.scale.z * 0.5f}; // const-ok: a thin band
        out.add(box, {at[slot] + l.offset + Vec3{0.0f, -look.pawnSize.y * l.scale.y * 0.1f, 0.0f}, accent.value, normalize(facing * l.rotation), band,
                      render::instanceFlash(0, l.flash)}); // const-ok: around the waist of the 1.7 m forms
    }
    // Afterimages: smaller, fading copies behind boosted survivors
    chars.ghosts.clear();
    juice.ghosts(chars.ghosts);
    for (const Juice::Ghost& g : chars.ghosts) {
        const Color c = look.playerColors[g.slot % look.playerColors.size()];
        const f32 k = 0.4f + 0.5f * g.fade; // const-ok: oldest is 40% size
        out.add(box, {g.position, c.value, Quat{}, look.pawnSize * k, render::instanceFlash(0, 0.5f * (1.0f - g.fade))});
    }
    // Marker over a new tagger, and the arrow toward the nearest tagger (survivors)
    Vec3 markAt;
    f32 markScale = 0.0f;
    Quat markRot;
    if (juice.taggerMarker(markAt, markScale, markRot))
        out.add(box, {markAt, look.juice.markerColor.value, markRot, Vec3{markScale, markScale, markScale * 0.4f}, render::instanceFlash(0, 0.3f)});
    Vec3 arrowAt;
    Quat arrowRot;
    f32 near = 0.0f;
    if (local < current.playerCount && juice.hunterArrow(arrowAt, arrowRot, near))
        out.add(box, {arrowAt, look.juice.taggerColor.value, arrowRot, look.juice.arrowSize * (0.5f + 0.5f * near), render::instanceFlash(0, near * 0.5f)});
}

} // namespace fusetag
