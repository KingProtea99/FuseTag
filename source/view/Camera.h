#pragma once

#include "sim/World.h"
#include "view/tuning/CameraTuning.h"

#include "mealkit/camera/Brain.h"
#include "mealkit/input/Actions.h"
#include "mealkit/platform/Window.h"
#include "mealkit/render/Renderer.h"

// Game camera: the engine camera brain (mealkit/camera/Brain.h) over the scene's virtual cameras, with the player's look/zoom input.
// Without virtual cameras in the scene, CameraTuning::fallback (third-person spring arm) follows my character. Unrelated to the simulation.
namespace fusetag {

struct GameCamera {
    mealkit::camera::Brain brain;
    bool orbiting = false;
    bool waitingClick = false; // window focus came back: the cursor is free until the first click
    bool swallowing = false;  // that click is still held: not passed on to the controls
    bool lockLook = false;    // stirring: the mouse circles the ladle, the camera holds still
    mealkit::Vec2 look;
    mealkit::f32 zoom = 0.0f;
    mealkit::f32 profile = 0.0f; // 0 = survivor camera, 1 = tagger camera (moves toward the role's value over profileBlend)
    // Stirring: a view from above the cauldron that blends in over topBlend (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 1)
    bool topOn = false;             // set before update: I stir topCenter's cauldron
    mealkit::Vec3 topCenter;        // kept while blending out
    mealkit::f32 top = 0.0f;        // 0 = third person, 1 = top view
    // Wall avoidance (tight spaces): fractions 0..1 of the shoulder offset and of the arm that are free. They drop at once when a wall
    // comes closer and grow back over armRecover, so the camera doesn't flicker along a wall
    mealkit::f32 shoulder = 1.0f;
    mealkit::f32 arm = 1.0f;

    void load(const mealkit::scene::Scene& flat, const CameraTuning& tuning);
    // Every frame: actions orbit (rotate with look while held), turn (rotate immediately, pad), zoom (zoom amount)
    // Returns whether the controls (buttons) may be read this frame: false while the mouse is free or its capturing click is held
    bool control(mealkit::Window& window, const mealkit::input::Actions& actions, const CameraTuning& tuning);
    void release(mealkit::Window& window, const mealkit::input::Actions& actions); // menus open: no turning
    // Moves the brain. target = my character or the one I spectate (nullptr while waiting to respawn), followed = its body (the spring arm
    // wall rays skip it), world for those rays, shake from the feedback table
    // tagger: my role (blends the tagger camera profile in). The follow point moves to the camera's right by shoulderOffset
    void update(const World& world, const Pawn* followed, const mealkit::Vec3* target, mealkit::f32 dt, mealkit::f32 fov, mealkit::Vec3 shake,
                bool tagger, const CameraTuning& tuning);
    void apply(mealkit::render::Viewport viewport, const CameraTuning& tuning, mealkit::render::FrameParams& frame) const;
    mealkit::Vec3 forward() const { return brain.flatForward(); } // horizontal forward (move input → world direction)
};

} // namespace fusetag
