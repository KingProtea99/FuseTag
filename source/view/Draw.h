#pragma once

#include "sim/World.h"
#include "view/Juice.h"
#include "view/ViewTuning.h"

#include "mealkit/asset/AnimStates.h"
#include "mealkit/asset/ModelCache.h"
#include "mealkit/render/DrawList.h"
#include "mealkit/render/Renderer.h"
#include "mealkit/scene/Scene.h"

#include <array>
#include <string>
#include <vector>

// Scene drawing. Simulation state is only read.
namespace fusetag {

// Scene environment → view (sun, sky, fog, HDRI, post effects)
void applyEnvironment(const mealkit::scene::Environment& env, mealkit::asset::ModelCache& models, mealkit::render::FrameParams& frame);
// Scene point lights and reflection probes → view (frame points at the vectors: they must live for the frame)
void applyLights(const mealkit::scene::Scene& scene, std::vector<mealkit::render::PointLight>& lights, mealkit::render::FrameParams& frame);
void applyProbes(const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models,
                 std::vector<mealkit::render::ReflectionProbe>& probes, mealkit::render::FrameParams& frame);
// Static scene objects (spawn points and areas aren't drawn)
void drawScene(const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models, const Vec3& eye, mealkit::f64 viewTime,
               mealkit::render::DrawList& out);
// Character animation state kept between frames (skinned model + tables/animation.table)
struct CharacterView {
    mealkit::asset::AnimStates states; // loaded by GameSession, reloaded when the file changes
    std::array<mealkit::asset::AnimInstance, mealkit::session::kMaxPlayers> anims{};
    std::array<mealkit::asset::AnimParams, mealkit::session::kMaxPlayers> params{};
    std::array<f32, mealkit::session::kMaxPlayers> yaw{};
    std::array<bool, mealkit::session::kMaxPlayers> seen{};
    std::array<mealkit::asset::AnimInstance, mealkit::session::kMaxPlayers> decoyAnims{}; // Mirror's Decoy, by pool order (running)
    mealkit::f64 time = -1.0; // view time of the last update
    std::vector<std::pair<std::string, Vec3>> events; // animation events (footsteps) for ctx.feedback
    // Scratch buffers reused every frame (kept here instead of thread_local statics)
    std::vector<std::string> fired;
    std::vector<mealkit::asset::JointPose> pose;
    std::vector<mealkit::asset::BoneMatrix> palette;
    std::vector<Juice::Ghost> ghosts;
    // The capsule figure (FigureTuning), by slot: the walk phase (m walked / stride, wraps at 1), the fall (0 standing .. 1 lying,
    // `downedFor` seconds since going down, -1 standing), the head's turn from the body, and the hands and feet where they were last frame
    // (they follow their spots a little late: floaty while walking, floppy while falling)
    struct Figure {
        f32 phase = 0.0f;
        f32 fall = 0.0f;
        f32 downedFor = -1.0f;
        f32 headYaw = 0.0f;
        f32 clock = 0.0f; // seconds, for breathing
        f32 shove = 0.0f; // 1 right after an attack, down to 0: the hands punch forward
        std::array<Vec3, 4> limbs{}; // hand L, hand R, foot L, foot R (world)
        bool placed = false;
    };
    std::array<Figure, mealkit::session::kMaxPlayers> figures{};
    std::array<Figure, mealkit::session::kMaxPlayers> decoyFigures{}; // Mirror's Decoy, by pool order
    // The tick before `current` and how far between them this frame is (GameSession sets them before drawWorld): ragdoll parts are
    // interpolated like the character centers
    const WorldState* previous = nullptr;
    f32 alpha = 1.0f;
};

// Interpolated character centers by player slot (has = the slot has a character)
void pawnPositions(const WorldState& previous, const WorldState& current, f32 alpha, std::array<Vec3, mealkit::session::kMaxPlayers>& at,
                   std::array<bool, mealkit::session::kMaxPlayers>& has);
// The scene's own models for its windows and barriers (a map's look: the swamp's root sills and reed walls), in the order the World
// loads them; an empty name draws the View tuning's model
struct MapObjectLooks {
    std::vector<std::string> windows, barriers;
};
MapObjectLooks mapObjectLooks(const mealkit::scene::Scene& flat);
// Windows (sills), exit gates (closed, powered, open), the hatch and magic barriers (a glowing wall when raised, a floor rune before)
// barrierRise: per barrier, 0 just raised .. 1 fully up (view-side clock, GameSession); nullptr = all up
void drawMapObjects(const WorldState& current, const ViewTuning& look, const MapObjectLooks& looks, mealkit::f64 viewTime, const mealkit::f32* barrierRise,
                    mealkit::asset::ModelCache& models, const Vec3& eye, mealkit::render::DrawList& out);
// Firewalls, frost fields, vines, revealed cauldrons (taggers), Brew Sense beacons, crows (footprints and sealed windows are in view/Vfx.h)
void drawEffects(const World& world, const WorldState& current, u32 local, const ViewTuning& look, mealkit::f64 viewTime,
                 mealkit::asset::ModelCache& models, mealkit::render::DrawList& out);
// Cauldrons: a light pillar while stirred, the brew level as a widening disc, a red lid while locked, a tall pillar when done
void drawCauldrons(const World& world, const WorldState& current, const ViewTuning& look, mealkit::f64 viewTime,
                   mealkit::asset::ModelCache& models, mealkit::render::DrawList& out);
// Characters (with juice's squash, lean and flash): taggers bigger and glowing crimson, downed survivors lying low
void drawWorld(const World& world, const WorldState& current, const std::array<Vec3, mealkit::session::kMaxPlayers>& at,
               const std::array<bool, mealkit::session::kMaxPlayers>& has, const ViewTuning& look, const Juice& juice,
               CharacterView& chars, mealkit::f64 viewTime, mealkit::asset::ModelCache& models, const Vec3& eye, mealkit::render::DrawList& out);

} // namespace fusetag
