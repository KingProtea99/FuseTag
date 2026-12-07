#include "view/Draw.h"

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

void drawWorld(const WorldState& current, const std::array<Vec3, session::kMaxPlayers>& at, const std::array<bool, session::kMaxPlayers>& has,
               u32 local, const ViewTuning& look, const Juice& juice, CharacterView& chars, f64 viewTime, asset::ModelCache& models,
               render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    const asset::Model* figure = look.pawnModel.empty() ? nullptr : models.get(look.pawnModel);
    if (figure && !figure->skinned()) figure = nullptr;
    const i32 set = figure ? chars.states.findSet(look.animSet) : -1;
    // Animation advances by view time (stops during hitstop like the rest of the view)
    const f32 dt = chars.time < 0.0 ? 0.0f : static_cast<f32>(std::clamp(viewTime - chars.time, 0.0, 0.1));
    chars.time = viewTime;
    chars.events.clear();
    for (u32 slot = 0; slot < session::kMaxPlayers; ++slot) {
        if (!has[slot]) continue;
        const PlayerSlot& p = current.slots[slot];
        Color color = look.playerColors[slot % look.playerColors.size()];
        PawnLook l = juice.look(slot);
        const bool tagger = p.role == Role::Tagger;
        const bool downed = p.role == Role::Survivor && p.health == Health::Downed;
        if (tagger) { // M8: the set's tagger form. For now bigger and tinted crimson
            l.scale = l.scale * look.juice.taggerScale;
            color.value = mixColor(color.value, look.juice.taggerColor.value, look.juice.taggerTint);
        }
        if (downed) l.scale.y *= look.juice.downedHeight; // lying on the floor (M8: crawl animation)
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
