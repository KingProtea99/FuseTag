#include "view/Draw.h"

#include "sim/Interact.h"

#include "mealkit/render/ModelDraw.h"
#include "mealkit/render/SceneLights.h"

#include <algorithm>
#include <cmath>
#include <vector>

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

} // namespace

// A static (unskinned) model by path, or nullptr when the path is empty, missing or skinned: the caller then draws its box
const asset::Model* staticModel(asset::ModelCache& models, const std::string& file) {
    const asset::Model* model = file.empty() ? nullptr : models.get(file);
    return model && !model->skinned() ? model : nullptr;
}

// Draws a unit-sized model (-0.5..0.5 on every axis) stretched to `size`, turned by `yaw` radians about +y
void addUnitModel(asset::ModelCache& models, const asset::Model& model, const Vec3& eye, const Vec3& at, const Vec3& size, f32 yaw, u32 flash,
                  render::DrawList& out) {
    const Quat turn = quatFromAxisAngle({0, 1, 0}, yaw);
    const render::InstanceData instance{at, 0xFFFFFFFFu, turn, size, flash};
    render::addModel(out, model, models.pickLod(model, eye, at, size), instance);
}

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
        // A plain box with alpha 0 is collision only: the map's looks are textured meshes drawn by decorations (art/maps/make_academy_scene.py)
        if (e.model.empty() && (e.color >> 24) == 0) continue;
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

void drawMapObjects(const WorldState& current, const ViewTuning& look, f64 viewTime, const f32* barrierRise, asset::ModelCache& models, const Vec3& eye, render::DrawList& out) {
    const asset::Model* windowModel = staticModel(models, look.windowModel);
    const asset::Model* cabinetModel = staticModel(models, look.cabinetModel);
    const asset::Model* barrierModel = staticModel(models, look.barrierModel);
    const asset::Model* barrierDownModel = staticModel(models, look.barrierDownModel);
    const render::MeshId box = models.boxMesh();
    const JuiceTuning& j = look.juice;
    for (u32 i = 0; i < current.windowCount; ++i) {
        const WindowSpot& w = current.windows[i];
        const f32 height = (w.top - w.center.y) * 2.0f;
        const Vec3 size = w.axis.x != 0.0f ? Vec3{w.halfDepth * 2.0f, height, w.halfWidth * 2.0f} : Vec3{w.halfWidth * 2.0f, height, w.halfDepth * 2.0f};
        // Wider than the wall on both faces: the same thickness as the wall drew coplanar faces (z-fighting)
        const Vec3 proud = w.axis.x != 0.0f ? Vec3{look.sillProud, 0.0f, 0.0f} : Vec3{0.0f, 0.0f, look.sillProud};
        if (windowModel) // the model's thin side is z: width along x, turned a quarter when the wall runs along z
            addUnitModel(models, *windowModel, eye, w.center, Vec3{w.halfWidth * 2.0f, height, w.halfDepth * 2.0f + look.sillProud},
                         w.axis.x != 0.0f ? 1.5707964f : 0.0f, 0, out);
        else out.add(box, {w.center, j.windowColor.value, Quat{}, size + proud, 0});
    }
    for (u32 i = 0; i < current.cabinetCount; ++i) {
        const CabinetSpot& c = current.cabinets[i];
        const f32 width = 1.0f, height = 2.0f; // const-ok: the graybox cabinet size (Cabinet objects in the scene are 1 x 2 x 0.8)
        const Vec3 body = c.front.x != 0.0f ? Vec3{c.halfDepth * 2.0f, height, width} : Vec3{width, height, c.halfDepth * 2.0f};
        if (cabinetModel) { // the model's door faces -z: turn it to the cabinet's front; its own door is part of the model
            const f32 yaw = std::atan2(-c.front.x, -c.front.z);
            const f32 glow = c.user != kNoSlot ? 0.25f : 0.0f; // const-ok: a faint glow while someone hides inside
            addUnitModel(models, *cabinetModel, eye, Vec3{c.center.x, c.floor + height * 0.5f, c.center.z}, Vec3{width, height, c.halfDepth * 2.0f}, yaw,
                         render::instanceFlash(0, glow), out);
            continue;
        }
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
        if (b.state == BarrierState::Raised && barrierModel) { // the model's thin side is z: turn it when the wall runs along z
            const bool alongZ = b.halfExtents.z > b.halfExtents.x;
            const Vec3 size = (alongZ ? Vec3{b.halfExtents.z * 2.0f, b.halfExtents.y * 2.0f, b.halfExtents.x * 2.0f} : b.halfExtents * 2.0f) +
                              Vec3{0.0f, 0.0f, look.sillProud}; // a little thicker than the wall: no coplanar faces
            // Rising out of the floor: grows up from its foot with a small overshoot, flashing bright, then settles into the pulse
            const f32 t = barrierRise ? std::clamp(barrierRise[i], 0.0f, 1.0f) : 1.0f;
            const f32 u = t - 1.0f, grow = 1.0f + 2.70158f * u * u * u + 1.70158f * u * u; // const-ok: ease-out-back (about 10 % overshoot)
            const f32 hy = size.y * std::max(grow, 0.02f); // const-ok: never zero
            const Vec3 at{b.center.x, b.center.y - b.halfExtents.y + hy * 0.5f, b.center.z};
            const f32 flare = (1.0f - t) * (1.0f - t) * j.barrierRiseFlash;
            addUnitModel(models, *barrierModel, eye, at, Vec3{size.x * (0.6f + 0.4f * std::min(t * 2.0f, 1.0f)), hy, size.z}, alongZ ? 1.5707964f : 0.0f, // const-ok: narrow at first
                         render::instanceFlash(0, std::min(1.0f, j.barrierGlow * (0.6f + 0.4f * pulse) + flare)), out);
        } else if (b.state == BarrierState::Raised) {
            const f32 t = barrierRise ? std::clamp(barrierRise[i], 0.0f, 1.0f) : 1.0f;
            const f32 hy = b.halfExtents.y * 2.0f * std::max(1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t), 0.02f); // const-ok: ease-out-cubic
            out.add(box, {Vec3{b.center.x, b.center.y - b.halfExtents.y + hy * 0.5f, b.center.z}, j.barrierColor.value, Quat{}, Vec3{b.halfExtents.x * 2.0f, hy, b.halfExtents.z * 2.0f},
                          render::instanceFlash(0, std::min(1.0f, j.barrierGlow * (0.6f + 0.4f * pulse) + (1.0f - t) * j.barrierRiseFlash))}); // const-ok: pulse range
        } else if (b.state == BarrierState::Down && barrierDownModel) { // a rolled scroll on the floor, pulsing: ready to raise
            const bool alongZ = b.halfExtents.z > b.halfExtents.x;
            const f32 h = look.barrierDownHeight;
            const Vec3 size{(alongZ ? b.halfExtents.z : b.halfExtents.x) * 2.0f, h, h};
            addUnitModel(models, *barrierDownModel, eye, Vec3{b.center.x, b.center.y - b.halfExtents.y + h * 0.5f, b.center.z}, size,
                         alongZ ? 1.5707964f : 0.0f, render::instanceFlash(0, j.barrierGlow * 0.5f * pulse), out); // const-ok: a softer pulse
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
    const f32 pulse = 0.5f + 0.5f * std::sin(static_cast<f32>(viewTime) * 5.0f); // const-ok: glow pulse rate
    if (tagger) { // Boil Over: hidden information drawn only for taggers (lockstep: a rendering rule); the footprints are in view/Vfx.cpp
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

void drawPickups(const World& world, const WorldState& current, u32 local, const ViewTuning& look, f64 viewTime, asset::ModelCache& models,
                 const Vec3& eye, render::DrawList& out) {
    const asset::Model* sourceModel = staticModel(models, look.herbSourceModel);
    // One model per herb row (prefix + id + ".glb"), looked up once per frame; a herb without one stays a cube
    std::vector<const asset::Model*> herbModels(world.tables.herbs.ids.size(), nullptr);
    for (u32 h = 0; h < herbModels.size(); ++h) herbModels[h] = staticModel(models, look.herbModelPrefix + world.tables.herbs.ids[h] + ".glb");
    // Needed, collected or not needed by me (docs/IMPROVEMENTS_2026-12-09c/07_QUEST_UI.md 2): a herb I still need keeps its color and
    // glows; one I already have keeps its color a little darker; one I don't need is the gray copy (art/models/make_gray_herbs.py),
    // darker, no glow. A tagger needs none, and sees them all as collected (colored, not glowing)
    std::vector<const asset::Model*> grayModels(herbModels.size(), nullptr);
    for (u32 h = 0; h < grayModels.size(); ++h) grayModels[h] = staticModel(models, look.herbModelPrefix + world.tables.herbs.ids[h] + "_gray.glb");
    const bool survivor = local < current.playerCount && current.slots[local].role == Role::Survivor;
    const u32 neededBits = survivor ? neededHerbs(world, local) : 0u;
    const u32 heldBits = survivor ? current.slots[local].herbs : 0u;
    enum class Want : u8 { Needed, Collected, Unneeded };
    auto want = [&](u32 herb) {
        if (!survivor) return Want::Collected;
        const u32 bit = 1u << herb;
        if ((neededBits & bit) == 0) return Want::Unneeded;
        return (heldBits & bit) ? Want::Collected : Want::Needed;
    };
    auto drawHerb = [&](u32 herb, const Vec3& at, f32 size, f32 spin, f32 glow) {
        const Want w = want(herb);
        const asset::Model* model = w == Want::Unneeded && grayModels[herb] ? grayModels[herb] : herbModels[herb];
        const u32 color = w == Want::Collected ? 0xFFCCCCCCu : 0xFFFFFFFFu; // const-ok: 80 percent
        const u32 flash = w == Want::Needed ? render::instanceFlash(0, glow) : 0u;
        const Vec3 s{size, size, size};
        render::addModel(out, *model, models.pickLod(*model, eye, at, s), {at, color, quatFromAxisAngle({0, 1, 0}, spin), s, flash});
    };
    const render::MeshId box = models.boxMesh();
    const JuiceTuning& j = look.juice;
    const f32 time = static_cast<f32>(viewTime);
    auto herbColor = [&](u32 herb) { return herb < world.tables.herbs.size() ? world.tables.herbs[herb].color.value : 0xFFFFFFFFu; };
    for (u32 i = 0; i < current.herbSpotCount; ++i) {
        const HerbSpot& spot = current.herbSpots[i];
        const Vec3 base = spot.position + Vec3{0.0f, j.sourceSize.y * 0.5f, 0.0f};
        if (sourceModel) addUnitModel(models, *sourceModel, eye, base, j.sourceSize, 0.0f, 0, out);
        else out.add(box, {base, 0xFF404850u, Quat{}, j.sourceSize, 0});
        for (u32 k = 0; k < spot.stock; ++k) { // stock: cubes in a row on the base
            const f32 x = (static_cast<f32>(k) - 0.5f * static_cast<f32>(spot.maxStock - 1)) * j.stockSize * 1.3f; // const-ok: spacing
            const Vec3 at = base + Vec3{x, j.sourceSize.y * 0.5f + j.stockSize * 0.5f, 0.0f};
            if (spot.herb < herbModels.size() && herbModels[spot.herb]) {
                const f32 size = j.stockSize * look.herbModelScale;
                drawHerb(spot.herb, at, size, time + static_cast<f32>(k), 0.25f); // const-ok: a little glow
                continue;
            }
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
        if (herb.herb < herbModels.size() && herbModels[herb.herb]) {
            const f32 size = j.droppedSize * look.herbModelScale;
            drawHerb(herb.herb, herb.position + Vec3{0.0f, size * 0.5f + bob, 0.0f}, size, time * 2.0f, 0.3f); // const-ok: spin, glow
            continue;
        }
        out.add(box, {herb.position + Vec3{0.0f, j.droppedSize * 0.5f + bob, 0.0f}, herbColor(herb.herb),
                      quatFromAxisAngle({0, 1, 0}, time * 2.0f), Vec3{j.droppedSize, j.droppedSize, j.droppedSize}, render::instanceFlash(0, 0.3f)}); // const-ok: spin, glow
    }
}

// ---- The floating capsule figure (FigureTuning, docs/IMPROVEMENTS_2026-12-09c/03_CHARACTER.md 1)
namespace {

constexpr f32 kPi = 3.14159265f; // const-ok: pi

f32 wrapAngle(f32 a) {
    while (a > kPi) a -= 2.0f * kPi; // const-ok: a full turn
    while (a < -kPi) a += 2.0f * kPi; // const-ok: a full turn
    return a;
}

void addPart(asset::ModelCache& models, const asset::Model* model, const Vec3& eye, const Vec3& at, const Quat& rotation, const Vec3& scale,
             u32 color, u32 flash, render::DrawList& out) {
    if (!model) return;
    const render::InstanceData instance{at, color, rotation, scale, flash};
    render::addModel(out, *model, models.pickLod(*model, eye, at, scale), instance);
}

// What one character looks like this frame
struct FigureDraw {
    Vec3 ground;       // the point on the ground under the character
    f32 yaw = 0.0f;    // where the body faces (radians about +y, 0 = +z)
    f32 aimYaw = 0.0f; // where the player looks
    f32 speed = 0.0f;  // horizontal speed (m/s)
    bool air = false, downed = false, cheer = false, attacked = false;
    f32 dive = 0.0f;   // Dead Hard: 0..1 of the dive pose (leaning far forward, hands out)
    Vec3 scale{1, 1, 1}; // the form's size and the squash
    Quat squash;         // the squash's lean (Juice)
    u32 bodyColor = 0xFFFFFFFFu, limbColor = 0xFFFFFFFFu, headColor = 0xFFFFFFFFu, flash = 0;
    const std::string* prop = nullptr;
    const std::string* monster = nullptr; // a tagger's monster form: its own body, head, hand and foot models (sets.table `monster`)
};

// The four parts of a figure: the capsule kit, or a monster's own (untinted: the monster's colors are in its models)
struct FigureParts {
    const asset::Model *body = nullptr, *head = nullptr, *hand = nullptr, *foot = nullptr;
};
FigureParts figureParts(asset::ModelCache& models, const FigureTuning& ft, const FigureDraw& d) {
    FigureParts p;
    if (d.monster && !d.monster->empty()) {
        p.body = staticModel(models, *d.monster + "_body.glb");
        p.head = staticModel(models, *d.monster + "_head.glb");
        p.hand = staticModel(models, *d.monster + "_hand.glb");
        p.foot = staticModel(models, *d.monster + "_foot.glb");
        if (p.body && p.head && p.hand && p.foot) return p;
    }
    p.body = staticModel(models, ft.body);
    p.head = staticModel(models, ft.head);
    p.hand = staticModel(models, ft.hand);
    p.foot = staticModel(models, ft.foot);
    return p;
}

// Places and draws the parts. Returns false when the body model is missing (the caller draws the old figure)
bool drawFigure(asset::ModelCache& models, const FigureTuning& ft, const Vec3& eye, f32 dt, CharacterView::Figure& fig, f32& yaw,
                const FigureDraw& d, std::vector<std::pair<std::string, Vec3>>& events, render::DrawList& out) {
    const FigureParts parts = figureParts(models, ft, d);
    const asset::Model *body = parts.body, *head = parts.head, *hand = parts.hand, *foot = parts.foot;
    if (!body) return false;
    const bool monster = d.monster && body != staticModel(models, ft.body);
    const asset::Model* prop = d.prop && !monster ? staticModel(models, *d.prop) : nullptr;
    fig.clock += dt;
    fig.shove = d.attacked ? 1.0f : std::max(0.0f, fig.shove - dt / 0.3f); // const-ok: the punch lasts 0.3 s

    // Falling over when downed (forward, a little bounce), getting back up when healed
    f32 tilt = 0.0f;
    if (d.downed) {
        fig.downedFor = fig.downedFor < 0.0f ? 0.0f : fig.downedFor + dt;
        const f32 t = fig.downedFor;
        if (t < ft.fallTime) {
            const f32 k = t / std::max(ft.fallTime, 0.01f); // const-ok: no divide by zero
            tilt = std::max(fig.fall * fig.fall, k * k) * kPi * 0.5f; // const-ok: accelerating like a fall; a quarter turn
        } else {
            const f32 u = t - ft.fallTime;
            tilt = kPi * 0.5f - ft.fallBounce * std::exp(-u * 7.0f) * std::fabs(std::sin(u * 16.0f)); // const-ok: a damped bounce
        }
        fig.fall = std::clamp(tilt / (kPi * 0.5f), 0.0f, 1.0f); // const-ok: as a fraction
    } else {
        fig.downedFor = -1.0f;
        fig.fall = std::max(0.0f, fig.fall - dt / std::max(ft.riseTime, 0.01f)); // const-ok: no divide by zero
        tilt = fig.fall * fig.fall * (3.0f - 2.0f * fig.fall) * kPi * 0.5f; // const-ok: smoothstep of a quarter turn
    }
    const f32 lying = std::clamp(tilt / (kPi * 0.5f), 0.0f, 1.0f); // const-ok: as a fraction
    tilt += d.dive * ft.diveLean; // Dead Hard: thrown forward (after `lying`: the body dives, it doesn't lie down)

    // Turning: the body faces where it moves (drawWorld), the head where the player looks, up to headYawMax; past that a standing body
    // turns after it
    const f32 maxHead = ft.headYawMax * (kPi / 180.0f); // const-ok: degrees to radians
    f32 want = wrapAngle(d.aimYaw - yaw);
    if (d.speed < 0.5f && !d.downed && std::fabs(want) > maxHead) { // const-ok: standing
        const f32 over = want - std::copysign(maxHead, want);
        yaw = wrapAngle(yaw + over * std::min(1.0f, ft.bodyFollow * dt));
        want = wrapAngle(d.aimYaw - yaw);
    }
    want = d.downed ? 0.0f : std::clamp(want, -maxHead, maxHead);
    fig.headYaw += (want - fig.headYaw) * std::min(1.0f, ft.headTurn * dt);

    // Walking: one phase for both feet (left lands at 0, right at 0.5) and the arms swinging against them
    const f32 before = fig.phase;
    fig.phase += d.speed * dt / std::max(ft.stride, 0.1f); // const-ok: no divide by zero
    if (!d.downed && !d.air && d.speed > 0.5f && std::floor(before * 2.0f) != std::floor(fig.phase * 2.0f)) // const-ok: two steps a cycle
        events.emplace_back("Footstep", d.ground);
    fig.phase -= std::floor(fig.phase);
    const f32 run = std::clamp(d.speed / std::max(ft.runSpeed, 0.1f), 0.0f, 1.0f); // const-ok: no divide by zero
    const f32 amp = std::clamp(d.speed / 2.0f, 0.0f, 1.0f) * (1.0f - lying) * (d.air ? 0.0f : 1.0f); // const-ok: full stride from 2 m/s
    const f32 w = 2.0f * kPi * fig.phase; // const-ok: a full turn
    const f32 bob = ft.bob * amp * std::fabs(std::sin(w)) + ft.breathe * (1.0f - amp) * std::sin(fig.clock * 2.2f); // const-ok: breathing rate
    const f32 bodyY = ft.hover + ft.bodyHeight * 0.5f + bob; // const-ok: center
    const f32 topY = ft.hover + ft.bodyHeight + bob;

    // Upright spots (local: +z forward, about the ground point) and lying ones (still in the upright frame: the tilt lays them down)
    const f32 stepZ = ft.stepLength * amp * (0.6f + 0.4f * run); // const-ok: longer strides when running
    const f32 airLift = d.air ? 0.15f : 0.0f; // const-ok: feet tucked up in the air
    std::array<Vec3, 4> upright = {
        Vec3{ft.handSide, ft.handHeight + bob, -ft.handSwing * amp * std::cos(w)},
        Vec3{-ft.handSide, ft.handHeight + bob, ft.handSwing * amp * std::cos(w)},
        Vec3{ft.footSide, ft.footHeight + airLift + ft.footLift * amp * std::max(0.0f, -std::sin(w)), stepZ * std::cos(w)},
        Vec3{-ft.footSide, ft.footHeight + airLift + ft.footLift * amp * std::max(0.0f, std::sin(w)), -stepZ * std::cos(w)},
    };
    if (d.air || d.cheer) { // hands up
        upright[0].y += 0.45f; // const-ok: raised
        upright[1].y += 0.45f; // const-ok: raised
    }
    if (d.dive > 0.0f) // Dead Hard: both hands reach out ahead of the dive
        for (u32 i = 0; i < 2; ++i) {
            upright[i].z += 0.55f * d.dive; // const-ok: reach
            upright[i].y += 0.25f * d.dive; // const-ok: up with the body's lean
        }
    if (fig.shove > 0.0f) { // a two-handed shove forward
        const f32 k = std::sin(fig.shove * kPi);
        for (u32 i = 0; i < 2; ++i) {
            upright[i].z += 0.45f * k; // const-ok: reach of the punch
            upright[i].x *= 1.0f - 0.4f * k; // const-ok: hands come together
            upright[i].y += 0.2f * k; // const-ok: chest height
        }
    }
    const f32 crawl = 2.0f * kPi * fig.phase; // const-ok: hands reach in turn while crawling
    const f32 flat = ft.bodyRadius; // lying: the body's local +z faces the ground, so local z = radius - height above the ground
    const std::array<Vec3, 4> prone = {
        Vec3{0.38f, topY + 0.15f + ft.crawlReach * std::max(0.0f, std::cos(crawl)), flat - 0.1f}, // const-ok: reaching past the head
        Vec3{-0.38f, topY + 0.15f + ft.crawlReach * std::max(0.0f, -std::cos(crawl)), flat - 0.1f}, // const-ok: same, the other hand
        Vec3{0.2f, ft.hover * 0.3f, flat - 0.07f},                                                    // const-ok: feet behind the body
        Vec3{-0.2f, ft.hover * 0.3f, flat - 0.07f},                                                   // const-ok: same
    };

    const Quat facing = normalize(quatFromAxisAngle({0, 1, 0}, yaw) * d.squash);
    const Quat tiltQ = quatFromAxisAngle({1, 0, 0}, tilt + ft.lean * run * (1.0f - lying));
    const Vec3 s = d.scale;
    auto place = [&](Vec3 local) {
        const Vec3 laid = rotate(tiltQ, Vec3{local.x * s.x, local.y * s.y, local.z * s.z}) + Vec3{0.0f, lying * flat * s.y, 0.0f};
        return d.ground + rotate(facing, laid);
    };
    const Quat bodyRot = normalize(facing * tiltQ);

    // Hands and feet follow their spots a little late (snap after a jump of more than 2 m: a teleport or the first frame)
    const f32 follow = std::min(1.0f, (d.downed ? ft.limbFollowLimp : ft.limbFollow) * dt);
    for (u32 i = 0; i < 4; ++i) {
        const Vec3 target = place(upright[i] + (prone[i] - upright[i]) * lying);
        Vec3& at = fig.limbs[i];
        if (!fig.placed || lengthSq(at - target) > 4.0f) at = target; // const-ok: 2 m squared
        else at = at + (target - at) * follow;
    }
    fig.placed = true;

    addPart(models, body, eye, place({0.0f, bodyY, 0.0f}), bodyRot, s, d.bodyColor, d.flash, out);
    const Vec3 headAt = place({0.0f, topY + ft.headGap, 0.0f});
    const Quat headRot = normalize(bodyRot * quatFromAxisAngle({0, 1, 0}, fig.headYaw));
    addPart(models, head, eye, headAt, headRot, s, d.headColor, d.flash, out);
    if (prop) addPart(models, prop, eye, headAt, headRot, s, d.headColor, d.flash, out);
    const Quat footRot = normalize(quatFromAxisAngle({0, 1, 0}, yaw) * quatFromAxisAngle({1, 0, 0}, tilt));
    for (u32 i = 0; i < 2; ++i) addPart(models, hand, eye, fig.limbs[i], bodyRot, s, d.limbColor, d.flash, out);
    for (u32 i = 2; i < 4; ++i) addPart(models, foot, eye, fig.limbs[i], footRot, s, 0xFFFFFFFFu, d.flash, out);
    return true;
}

// A limp character (downed or knocked over, sim/Players.cpp): the capsule figure's parts on the ragdoll's bodies. The body capsule rides
// the pelvis, the head the head, the hands and feet the far ends of the forearms and shins. `yaw` turns the parts about their own axis so
// the face keeps looking where the character faced when it fell (the ragdoll is made facing +z). Returns false without the models
bool drawRagdollFigure(asset::ModelCache& models, const FigureTuning& ft, const Vec3& eye, const mealkit::sim::Ragdoll& a,
                       const mealkit::sim::Ragdoll& b, f32 alpha, f32 yaw, const FigureDraw& d, render::DrawList& out) {
    using mealkit::sim::RagdollPart;
    const FigureParts parts = figureParts(models, ft, d);
    const asset::Model *body = parts.body, *head = parts.head, *hand = parts.hand, *foot = parts.foot;
    if (!body) return false;
    const bool monster = d.monster && body != staticModel(models, ft.body);
    const asset::Model* prop = d.prop && !monster ? staticModel(models, *d.prop) : nullptr;
    const Quat turn = quatFromAxisAngle({0, 1, 0}, yaw);
    auto pos = [&](RagdollPart part) {
        const u32 i = static_cast<u32>(part);
        return lerp(a.partPositions[i], b.partPositions[i], alpha);
    };
    auto rot = [&](RagdollPart part) {
        const u32 i = static_cast<u32>(part);
        return normalize(nlerp(a.partRotations[i], b.partRotations[i], alpha) * turn);
    };
    const f32 h = b.height;
    const Vec3 s = d.scale;
    const Quat pelvis = rot(RagdollPart::Pelvis);
    addPart(models, body, eye, pos(RagdollPart::Pelvis) + rotate(pelvis, Vec3{0.0f, ft.ragdollBodyOffset * h, 0.0f}), pelvis, s, d.bodyColor, d.flash, out);
    const Quat headRot = rot(RagdollPart::Head);
    const Vec3 headAt = pos(RagdollPart::Head);
    addPart(models, head, eye, headAt, headRot, s, d.headColor, d.flash, out);
    if (prop) addPart(models, prop, eye, headAt, headRot, s, d.headColor, d.flash, out);
    // The far end of a limb part: down its own axis (the rest pose hangs every limb down) by its half length and radius
    auto tip = [&](RagdollPart part) {
        const mealkit::sim::RagdollPartLayout& l = mealkit::sim::kRagdollLayout[static_cast<u32>(part)];
        return pos(part) + rotate(rot(part), Vec3{0.0f, -(l.half.y + l.half.x) * h, 0.0f});
    };
    addPart(models, hand, eye, tip(RagdollPart::LowerArmL), rot(RagdollPart::LowerArmL), s, d.limbColor, d.flash, out);
    addPart(models, hand, eye, tip(RagdollPart::LowerArmR), rot(RagdollPart::LowerArmR), s, d.limbColor, d.flash, out);
    addPart(models, foot, eye, tip(RagdollPart::ShinL), rot(RagdollPart::ShinL), s, 0xFFFFFFFFu, d.flash, out);
    addPart(models, foot, eye, tip(RagdollPart::ShinR), rot(RagdollPart::ShinR), s, 0xFFFFFFFFu, d.flash, out);
    return true;
}

} // namespace

void drawWorld(const World& world, const WorldState& current, const std::array<Vec3, session::kMaxPlayers>& at, const std::array<bool, session::kMaxPlayers>& has,
               const ViewTuning& look, const Juice& juice, CharacterView& chars, f64 viewTime, asset::ModelCache& models,
               const Vec3& eye, render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    const asset::Model* fallback = look.pawnModel.empty() ? nullptr : models.get(look.pawnModel); // used when a set names no model
    if (fallback && !fallback->skinned()) fallback = nullptr;
    const i32 set = chars.states.findSet(look.animSet); // one animation set for every form (they share a rig)
    // Animation advances by view time (stops during hitstop like the rest of the view)
    const f32 dt = chars.time < 0.0 ? 0.0f : static_cast<f32>(std::clamp(viewTime - chars.time, 0.0, 0.1));
    chars.time = viewTime;
    chars.events.clear();
    for (u32 i = 0; i < current.decorCount; ++i) { // the scene's movable statues: drawn exactly like an escaped survivor's statue
        const DecorStatue& d = current.decor[i];
        if (d.look >= world.tables.statues.size()) continue;
        const StatueLook& sl = world.tables.statues[d.look];
        const Vec3 center = d.position + Vec3{0.0f, (sl.size.y - look.pawnSize.y) * 0.5f, 0.0f};
        if (const asset::Model* m = staticModel(models, sl.model)) addUnitModel(models, *m, eye, center, sl.size, 0.0f, 0, out);
        else out.add(box, {center, sl.color.value, Quat{}, sl.size, 0});
    }
    for (u32 slot = 0; slot < session::kMaxPlayers; ++slot) {
        if (!has[slot]) continue;
        const PlayerSlot& p = current.slots[slot];
        if (hidden(p)) continue; // inside a cabinet: nobody sees them (lockstep: a rendering rule only)
        Color color = look.juice.taggerColor; // overwritten by the set's color; only used when a slot has no set
        PawnLook l = juice.look(slot);
        const bool hasSet = p.setId < world.tables.sets.size();
        if (hasSet) color = world.tables.sets[p.setId].color; // the body wears the set's color
        if (p.role == Role::Escaped) { // a statue: no player color, the chosen look (while choosing: me, glowing)
            const u32 rows = world.tables.statues.size();
            if (p.statueLook < rows) {
                const StatueLook& sl = world.tables.statues[p.statueLook];
                // The same model, size and white color as the decorative statues in the scene: nothing tells them apart (the disguise)
                const Vec3 center = at[slot] + Vec3{0.0f, (sl.size.y - look.pawnSize.y) * 0.5f, 0.0f};
                if (const asset::Model* m = staticModel(models, sl.model)) addUnitModel(models, *m, eye, center, sl.size, 0.0f, 0, out);
                else out.add(box, {center, sl.color.value, Quat{}, sl.size, 0});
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
        { // the floating capsule figure: the set's color on the body, the set's sign on the head (falls back to the old forms below)
            FigureDraw d;
            const Pawn* body = playerPawn(current, slot);
            d.ground = at[slot] + l.offset - Vec3{0.0f, body && body->ghost ? world.tuning.pawnHalfHeight : look.footOffset, 0.0f};
            const Vec3 move = juice.velocity(slot);
            d.speed = std::sqrt(move.x * move.x + move.z * move.z);
            d.air = std::fabs(move.y) > 1.5f && !downed; // const-ok: rising or falling fast
            d.downed = downed;
            d.cheer = current.flow.phase == MatchPhase::RoundEnd && p.escapeOrder > 0;
            d.attacked = juice.attacked(slot);
            d.aimYaw = std::atan2(p.aim.x, p.aim.z);
            d.scale = l.scale;
            d.squash = l.rotation;
            d.bodyColor = color.value;
            d.limbColor = mixColor(Color::rgb(255, 255, 255).value, color.value, 0.35f); // const-ok: hands a paler shade of the body
            d.headColor = tagger ? mixColor(Color::rgb(255, 255, 255).value, look.juice.taggerColor.value, look.figure.propTint)
                                 : Color::rgb(255, 255, 255).value; // const-ok: white = the model's own colors
            d.flash = render::instanceFlash(0, l.flash);
            if (hasSet && !world.tables.sets[p.setId].prop.empty()) d.prop = &world.tables.sets[p.setId].prop;
            if (tagger && hasSet && !world.tables.sets[p.setId].monster.empty()) { // the monster form, in its own colors
                d.monster = &world.tables.sets[p.setId].monster;
                d.bodyColor = d.limbColor = d.headColor = Color::rgb(255, 255, 255).value; // const-ok: white = the model's own colors
            }
            f32& yaw = chars.yaw[slot];
            if (!chars.seen[slot]) chars.figures[slot] = {};
            chars.seen[slot] = true;
            if (body && body->limp && body->mover.mode == mealkit::sim::MoveMode::Ragdoll) { // downed or knocked: on the ragdoll
                const Pawn* before = chars.previous ? playerPawn(*chars.previous, slot) : nullptr;
                const bool same = before && before->limp && before->mover.mode == mealkit::sim::MoveMode::Ragdoll &&
                                  chars.previous->slots[slot].pawn == p.pawn;
                chars.figures[slot].placed = false; // the floating hands and feet start from their spots when it stands up again
                chars.figures[slot].fall = 0.0f;
                if (drawRagdollFigure(models, look.figure, eye, same ? before->mover.ragdoll : body->mover.ragdoll, body->mover.ragdoll,
                                      same ? chars.alpha : 1.0f, yaw, d, out))
                    continue;
            }
            d.dive = p.deadHard.ready(current.tick) ? 0.0f : 1.0f;
            if (d.speed > 0.5f && !downed) { // const-ok: below this the character keeps facing where it was going
                const f32 d2 = wrapAngle(std::atan2(move.x, move.z) - yaw);
                yaw = wrapAngle(yaw + d2 * std::min(1.0f, look.turnSpeed * dt));
            }
            if (drawFigure(models, look.figure, eye, dt, chars.figures[slot], yaw, d, chars.events, out)) continue;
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
    }
    // Mirror's Decoy: the owner's tagger form running straight on, faintly see-through flicker aside, the same as the real one
    u32 di = 0;
    for (auto [id, d] : current.decoys) {
        if (di >= chars.decoyAnims.size() || d.owner >= current.playerCount) break;
        const PlayerSlot& o = current.slots[d.owner];
        if (o.setId >= world.tables.sets.size() || set < 0) continue;
        const CharacterSet& form = world.tables.sets[o.setId];
        if (di < chars.decoyFigures.size()) { // the same capsule figure as the real tagger
            FigureDraw fd;
            fd.ground = d.position - Vec3{0.0f, look.footOffset, 0.0f};
            fd.speed = d.speed;
            fd.yaw = std::atan2(d.direction.x, d.direction.z);
            fd.aimYaw = fd.yaw;
            fd.scale = form.taggerScale;
            Color c = form.color;
            c.value = mixColor(c.value, look.juice.taggerColor.value, look.juice.taggerTint);
            fd.bodyColor = c.value;
            fd.limbColor = mixColor(Color::rgb(255, 255, 255).value, c.value, 0.35f); // const-ok: as drawWorld
            fd.headColor = mixColor(Color::rgb(255, 255, 255).value, look.juice.taggerColor.value, look.figure.propTint); // const-ok: white base
            if (!form.prop.empty()) fd.prop = &form.prop;
            if (!form.monster.empty()) { // the same monster as the real tagger
                fd.monster = &form.monster;
                fd.bodyColor = fd.limbColor = fd.headColor = Color::rgb(255, 255, 255).value; // const-ok: white = the model's own colors
            }
            f32 yaw = fd.yaw;
            std::vector<std::pair<std::string, Vec3>> quiet; // a decoy's steps make no sound
            if (drawFigure(models, look.figure, eye, dt, chars.decoyFigures[di], yaw, fd, quiet, out)) {
                ++di;
                continue;
            }
        }
        const asset::Model* figure = form.taggerModel.empty() ? nullptr : models.get(form.taggerModel);
        if (!figure || !figure->skinned()) continue;
        asset::AnimParams params;
        params.set("speed", d.speed);
        asset::updateAnim(chars.states, set, figure->clips, chars.decoyAnims[di], params, dt, nullptr);
        asset::animPose(chars.states, figure->skeleton, figure->clips, chars.decoyAnims[di], chars.pose);
        asset::skinPalette(figure->skeleton, chars.pose, chars.palette);
        ++di;
        Color color = form.color;
        color.value = mixColor(Color::rgb(255, 255, 255).value, color.value, look.juice.formTint); // const-ok: white = the texture as it is
        color.value = mixColor(color.value, look.juice.taggerColor.value, look.juice.taggerFormTint);
        const Quat facing = quatFromAxisAngle({0, 1, 0}, std::atan2(d.direction.x, d.direction.z) + 3.14159265f);
        const Vec3 feet = d.position - Vec3{0.0f, look.footOffset, 0.0f};
        out.addSkinned(figure->lods[0], {feet, color.value, facing, form.taggerScale, 0}, chars.palette.data(), static_cast<u32>(chars.palette.size()));
    }
    // No arrow toward the nearest tagger: the terror radius heart in the HUD tells only how near (docs/IMPROVEMENTS_2026-12-09b.md 3.7)
}

} // namespace fusetag
